#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <json-c/json.h>

struct counts { long long in, read, write, out, denominator; };
struct model { char *name; struct counts c; struct model *next; };
struct seen { char *id, *model; struct counts c; struct seen *next; };
static struct model *models;
static struct seen *seen;
static time_t cutoff;
/* ponytail: at most 256 worktrees are included. */
static char *projects[256];
static size_t project_count;
static void project_paths(const char *cwd) {
    int fd[2]; pid_t pid=-1; int status=0;
    if (!pipe(fd)) {
        pid=fork();
        if (pid<0) { close(fd[0]); close(fd[1]); goto fallback; }
        if (!pid) {
            close(fd[0]); dup2(fd[1],STDOUT_FILENO); close(fd[1]);
            int nullfd=open("/dev/null",O_WRONLY);
            if (nullfd>=0) { dup2(nullfd,STDERR_FILENO); close(nullfd); }
            execlp("git","git","-C",cwd,"worktree","list","--porcelain",(char *)NULL);
            _exit(127);
        }
        close(fd[1]);
        FILE *f=fdopen(fd[0],"r");
        if (f) {
            char *line=NULL; size_t cap=0; ssize_t len;
            while ((len=getline(&line,&cap,f))>0) {
                if (len && line[len-1]=='\n') line[--len]=0;
                if (!strncmp(line,"worktree ",9) && line[9] && project_count<256) {
                    char *path=strdup(line+9);
                    if (path) projects[project_count++]=path;
                }
            }
            free(line); fclose(f);
        } else close(fd[0]);
        if (pid>0) { while (waitpid(pid,&status,0)<0 && errno==EINTR) {} }
    }
fallback:
    if (pid<=0 || !WIFEXITED(status) || WEXITSTATUS(status) || !project_count) {
        for (size_t i=0;i<project_count;i++) free(projects[i]);
        project_count=0;
        char *path=strdup(cwd);
        if (path) projects[project_count++]=path;
    }
}
static int in_project(const char *cwd) {
    for (size_t i=0;i<project_count;i++) {
        size_t n=strlen(projects[i]);
        if (!strncmp(cwd,projects[i],n) && (!cwd[n] || cwd[n]=='/' || (n==1 && projects[i][0]=='/'))) return 1;
    }
    return 0;
}
static json_object *field(json_object *o, const char *k) { json_object *v = NULL; if (o) json_object_object_get_ex(o,k,&v); return v; }
static const char *str(json_object *o, const char *k) { json_object *v=field(o,k); return v && json_object_is_type(v,json_type_string) ? json_object_get_string(v) : ""; }
static long long num(json_object *o, const char *k) { json_object *v=field(o,k); return v ? json_object_get_int64(v) : 0; }
static void add(const char *name, struct counts c, int sign) {
    if (!*name) name="unknown";
    struct model *m; for (m=models; m && strcmp(m->name,name); m=m->next) {}
    if (!m) { m=calloc(1,sizeof *m); m->name=strdup(name); m->next=models; models=m; }
    m->c.in+=sign*c.in; m->c.read+=sign*c.read; m->c.write+=sign*c.write; m->c.out+=sign*c.out; m->c.denominator+=sign*c.denominator;
}
static int recent(json_object *o) {
    const char *s=str(o,"timestamp");
    struct tm tm={0};
    const char *end=strptime(s,"%Y-%m-%dT%H:%M:%S",&tm);
    if (!end || end-s!=19) return 0;
    time_t utc=timegm(&tm);
    char normalized[20];
    if (strftime(normalized,sizeof normalized,"%Y-%m-%dT%H:%M:%S",&tm)!=19 ||
        strncmp(normalized,s,19)) return 0;
    if (*end=='.') {
        if (!isdigit((unsigned char)*++end)) return 0;
        while (isdigit((unsigned char)*end)) end++;
    }
    if (!strcmp(end,"Z")) return utc>=cutoff;
    if (*end!='+' && *end!='-') return 0;
    int sign=*end++=='+' ? 1 : -1;
    size_t len=strlen(end);
    if ((len!=4 && (len!=5 || end[2]!=':')) ||
        !isdigit((unsigned char)end[0]) || !isdigit((unsigned char)end[1]) ||
        !isdigit((unsigned char)end[len-2]) || !isdigit((unsigned char)end[len-1])) return 0;
    int hours=10*(end[0]-'0')+end[1]-'0', minutes=10*(end[len-2]-'0')+end[len-1]-'0';
    if (hours>23 || minutes>59) return 0;
    return utc-sign*(hours*3600+minutes*60)>=cutoff;
}
static void claude(const char *path) {
    FILE *f=fopen(path,"r"); if (!f) return;
    char *line=NULL; size_t cap=0;
    while (getline(&line,&cap,f)>0) {
        json_object *o=json_tokener_parse(line); if (!o) continue;
        json_object *msg=field(o,"message"), *u=field(msg,"usage");
        const char *id=str(msg,"id"), *name=str(msg,"model");
        if (!strcmp(str(o,"type"),"assistant") && *id && *name && u && recent(o)) {
            struct counts c={num(u,"input_tokens"),num(u,"cache_read_input_tokens"),num(u,"cache_creation_input_tokens"),num(u,"output_tokens"),0};
            c.denominator=c.in+c.read+c.write;
            /* ponytail: linear lookup is quadratic on very large transcript sets. */
            struct seen *s; for (s=seen;s && strcmp(s->id,id);s=s->next) {}
            if (!s) { s=calloc(1,sizeof *s); s->id=strdup(id); s->next=seen; seen=s; }
            else { add(s->model,s->c,-1); free(s->model); }
            s->model=strdup(name); s->c=c; add(name,c,1);
        }
        json_object_put(o);
    }
    free(line); fclose(f);
}
static long long token_delta(long long value, long long previous) {
    if (value <= 0) return 0;
    return previous < 0 || value < previous ? value : value - previous;
}

static void codex(const char *path) {
    FILE *f=fopen(path,"r"); if (!f) return;
    char *line=NULL; size_t cap=0; char cwd[PATH_MAX]="", model[256]="";
    struct counts previous={0};
    while (getline(&line,&cap,f)>0) {
        json_object *o=json_tokener_parse(line); if (!o) continue;
        const char *type=str(o,"type"); json_object *p=field(o,"payload");
        if (!strcmp(type,"session_meta") || !strcmp(type,"turn_context")) {
            if (*str(p,"cwd")) snprintf(cwd,sizeof cwd,"%s",str(p,"cwd"));
            if (*str(p,"model")) snprintf(model,sizeof model,"%s",str(p,"model"));
        } else if (!strcmp(type,"event_msg") && !strcmp(str(p,"type"),"token_count")) {
            json_object *u=field(field(p,"info"),"total_token_usage");
            if (u) {
                struct counts value={num(u,"input_tokens"),num(u,"cached_input_tokens"),num(u,"cache_write_input_tokens"),num(u,"output_tokens"),0};
                if (recent(o) && in_project(cwd)) {
                    /* These counters are one cumulative snapshot. A reset starts a new baseline. */
                    if (value.in<previous.in || value.read<previous.read ||
                        value.write<previous.write || value.out<previous.out)
                        previous=(struct counts){0};
                    struct counts delta={token_delta(value.in,previous.in),token_delta(value.read,previous.read),
                        token_delta(value.write,previous.write),token_delta(value.out,previous.out),0};
                    delta.denominator=delta.in;
                    if (delta.in || delta.read || delta.write || delta.out) add(model,delta,1);
                }
                previous=value;
            }
        }
        json_object_put(o);
    }
    free(line); fclose(f);
}
static void walk(const char *path, int is_codex, int depth) {
    DIR *d=opendir(path); if (!d) return; struct dirent *e;
    while ((e=readdir(d))) {
        if (e->d_name[0]=='.') continue;
        char *p=NULL; if (asprintf(&p,"%s/%s",path,e->d_name)<0) continue;
        struct stat st; if (!lstat(p,&st)) {
            if (S_ISDIR(st.st_mode) && depth>0) walk(p,is_codex,depth-1);
            else if (S_ISREG(st.st_mode) && st.st_mtime>=cutoff) {
                size_t n=strlen(e->d_name);
                if (n>6 && !strcmp(e->d_name+n-6,".jsonl") && (!is_codex || !strncmp(e->d_name,"rollout-",8)))
                    (is_codex ? codex : claude)(p);
            }
        }
        free(p);
    }
    closedir(d);
}
int usage_cmd(int argc, char **argv, const char *cwd) {
    long hours=24;
    if (argc>2) { char *end; if (argc!=4 || strcmp(argv[2],"--since")) goto bad; hours=strtol(argv[3],&end,10); if (!*argv[3] || *end || hours<0 || hours>INT_MAX/3600) goto bad; }
    cutoff=time(NULL)-hours*3600LL;
    const char *home=getenv("HOME"); if (!home) home=".";
    const char *project=getenv("CNTCTR_USAGE_CWD"); if (!project || !*project) project=cwd;
    project_paths(project);
    const char *cd=getenv("CNTCTR_USAGE_CLAUDE_DIR"), *xd=getenv("CNTCTR_USAGE_CODEX_DIR");
    char *cp=NULL,*xp=NULL;
    if (!cd || !*cd) {
        if (asprintf(&cp,"%s/.claude/projects",home)<0) cp=NULL;
        for (size_t i=0;cp && i<project_count;i++) {
            char *encoded=strdup(projects[i]);
            if (!encoded) continue;
            for (char *p=encoded;*p;p++) if (!isalnum((unsigned char)*p)) *p='-';
            char *path=NULL;
            if (asprintf(&path,"%s/%s",cp,encoded)>=0) { walk(path,0,2); free(path); }
            free(encoded);
        }
    }
    if (!xd || !*xd) { if (asprintf(&xp,"%s/.codex/sessions",home)<0) xp=NULL; xd=xp; }
    if (cd && *cd) walk(cd,0,2); if (xd) walk(xd,1,3);
    printf("%-28s %12s %12s %12s %12s %9s\n","model","input","cache read","cache write","output","hit %");
    for (struct model *m=models;m;m=m->next) {
        long long denom=m->c.denominator;
        /* Codex input already includes cached tokens. */
        printf("%-28s %12lld %12lld %12lld %12lld %8.1f%%\n",m->name,m->c.in,m->c.read,m->c.write,m->c.out,denom ? 100.0*m->c.read/denom : 0.0);
    }
    puts("agy: not counted"); free(cp); free(xp);
    for (size_t i=0;i<project_count;i++) free(projects[i]);
    project_count=0;
    while (models) {
        struct model *next=models->next;
        free(models->name); free(models);
        models=next;
    }
    while (seen) {
        struct seen *next=seen->next;
        free(seen->id); free(seen->model); free(seen);
        seen=next;
    }
    return 0;
 bad: fprintf(stderr,"usage: cntctr usage [--since hours]\n"); return 2;
}
