#ifndef CNTCTR_JSON_C_CONFIG_H
#define CNTCTR_JSON_C_CONFIG_H

/* Features used by json-c on macOS and Linux. */
#define ENABLE_THREADING 1
#define HAVE_ATOMIC_BUILTINS 1
#define HAVE_DECL_INFINITY 1
#define HAVE_DECL_ISINF 1
#define HAVE_DECL_ISNAN 1
#define HAVE_DECL_NAN 1
#define HAVE_DUPLOCALE 1
#define HAVE_FCNTL_H 1
#define HAVE_LIMITS_H 1
#define HAVE_LOCALE_H 1
#define HAVE_OPEN 1
#define HAVE_REALLOC 1
#define HAVE_SNPRINTF 1
#define HAVE_STDARG_H 1
#define HAVE_STRDUP 1
#define HAVE_STRINGS_H 1
#define HAVE_STRNCASECMP 1
#define HAVE_SYSLOG_H 1
#define HAVE_SYS_PARAM_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_USELOCALE 1
#define HAVE_VASPRINTF 1
#define HAVE_VSYSLOG 1
#define HAVE___THREAD 1
#define SPEC___THREAD __thread

#define SIZEOF_INT __SIZEOF_INT__
#define SIZEOF_INT64_T 8
#define SIZEOF_LONG __SIZEOF_LONG__
#define SIZEOF_LONG_LONG __SIZEOF_LONG_LONG__
#define SIZEOF_SIZE_T __SIZEOF_SIZE_T__
#define SIZEOF_SSIZE_T __SIZEOF_SIZE_T__
#define STDC_HEADERS 1

#if defined(__APPLE__)
#define HAVE_ARC4RANDOM 1
#define HAVE_XLOCALE_H 1
/* macOS newlocale() leaves the supplied locale allocated. */
#define NEWLOCALE_NEEDS_FREELOCALE 1
#elif defined(__linux__)
#define HAVE_DEV_RANDOM 1
#define HAVE_ENDIAN_H 1
#endif

#endif
