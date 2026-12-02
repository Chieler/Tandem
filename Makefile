CFLAGS ?= -std=c11 -O2 -Wall -Wextra
FLAGS = -pthread -Ivendor -Ivendor/quickjs
LIBS = -lsqlite3 -lm

JSONC_SRCS = $(wildcard vendor/json-c/*.c)
JSONC_OBJS = $(patsubst vendor/json-c/%.c,build/json-c/%.o,$(JSONC_SRCS))
JSONC_TEST_OBJS = $(patsubst vendor/json-c/%.c,build/json-c-test/%.o,$(JSONC_SRCS))
JSONC_HDRS = $(wildcard vendor/json-c/*.h)

QJS_SRCS = vendor/quickjs/dtoa.c vendor/quickjs/libregexp.c vendor/quickjs/libunicode.c vendor/quickjs/quickjs.c
QJS_OBJS = $(patsubst vendor/quickjs/%.c,build/qjs/%.o,$(QJS_SRCS))
QJS_TEST_OBJS = $(patsubst vendor/quickjs/%.c,build/qjs-test/%.o,$(QJS_SRCS))

QJS_HDRS = $(wildcard vendor/quickjs/*.h)

build/json-c/%.o: vendor/json-c/%.c $(JSONC_HDRS)
	@mkdir -p $(dir $@)
	$(CC) -std=c11 -O2 -DNDEBUG -D_GNU_SOURCE -D_DARWIN_C_SOURCE -w -c $< -o $@

build/json-c-test/%.o: vendor/json-c/%.c $(JSONC_HDRS)
	@mkdir -p $(dir $@)
	$(CC) -std=c11 -g -O1 -D_GNU_SOURCE -D_DARWIN_C_SOURCE -w -fsanitize=address,undefined -c $< -o $@

build/json-c/libjson-c.a: $(JSONC_OBJS)
	$(AR) rcs $@ $^

build/qjs/%.o: vendor/quickjs/%.c $(QJS_HDRS)
	@mkdir -p $(dir $@)
	$(CC) -std=c11 -O2 -D_GNU_SOURCE -w -c $< -o $@

build/qjs-test/%.o: vendor/quickjs/%.c $(QJS_HDRS)
	@mkdir -p $(dir $@)
	$(CC) -std=c11 -g -O1 -D_GNU_SOURCE -w -fsanitize=address -c $< -o $@

cntctr: cntctr.c kb.c kb.h fleet.c fleet.h hooks.c hooks.h usage.c code_schema.c code_schema.h code_js.c code_js.h code_mcp.c code_mcp.h code_daemon.c code_daemon.h $(QJS_OBJS) build/json-c/libjson-c.a
	$(CC) $(CFLAGS) $(FLAGS) -o $@ cntctr.c kb.c fleet.c hooks.c usage.c code_schema.c code_js.c code_mcp.c code_daemon.c $(QJS_OBJS) build/json-c/libjson-c.a $(LIBS)

cntctr-test: cntctr.c kb.c kb.h fleet.c fleet.h hooks.c hooks.h usage.c code_schema.c code_schema.h code_js.c code_js.h code_mcp.c code_mcp.h code_daemon.c code_daemon.h $(QJS_TEST_OBJS) $(JSONC_TEST_OBJS)
	$(CC) -std=c11 -g -O1 -Wall -Wextra -Werror -DCNTCTR_TEST_HOOKS -fsanitize=address,undefined $(FLAGS) -o $@ cntctr.c kb.c fleet.c hooks.c usage.c code_schema.c code_js.c code_mcp.c code_daemon.c $(QJS_TEST_OBJS) $(JSONC_TEST_OBJS) $(LIBS)

build/json-c/release-test: tests/json_c_release_test.c build/json-c/libjson-c.a
	$(CC) $(CFLAGS) -Ivendor -o $@ $^ -lm

test-json-c: build/json-c/release-test
	./build/json-c/release-test

test: cntctr-test test-json-c
	BIN=./cntctr-test bash test.sh

COV_BIN = build/cov/cntctr-test
COV_FLAGS = -fprofile-instr-generate -fcoverage-mapping

$(COV_BIN): cntctr.c kb.c kb.h fleet.c fleet.h hooks.c hooks.h usage.c code_schema.c code_schema.h code_js.c code_js.h code_mcp.c code_mcp.h code_daemon.c code_daemon.h $(QJS_TEST_OBJS) $(JSONC_TEST_OBJS)
	@mkdir -p $(dir $@)
	clang -std=c11 -g -O1 -Wall -Wextra -Werror -DCNTCTR_TEST_HOOKS -fsanitize=address,undefined $(COV_FLAGS) $(FLAGS) -o $@ cntctr.c kb.c fleet.c hooks.c usage.c code_schema.c code_js.c code_mcp.c code_daemon.c $(QJS_TEST_OBJS) $(JSONC_TEST_OBJS) $(LIBS)
	@ln -sf ../../watch.sh $(dir $@)watch.sh

cov: $(COV_BIN)
	@rm -rf build/cov/prof && mkdir -p build/cov/prof
	@rc=0; MallocNanoZone=0 LLVM_PROFILE_FILE="$(CURDIR)/build/cov/prof/cntctr-%8m.profraw" BIN="$(CURDIR)/$(COV_BIN)" bash test.sh < /dev/null || rc=$$?; \
	xcrun llvm-profdata merge -sparse build/cov/prof/*.profraw -o build/cov/merged.profdata && \
	xcrun llvm-cov report $(COV_BIN) -instr-profile=build/cov/merged.profdata -ignore-filename-regex='vendor/.*'; \
	exit $$rc

clean:
	rm -rf cntctr cntctr-test build *.dSYM

.PHONY: test test-json-c clean cov
