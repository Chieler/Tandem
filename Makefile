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

clean:
	rm -rf cntctr cntctr-test build *.dSYM

.PHONY: test test-json-c clean
