CC = cc

WARNINGS = -Wall -Wextra -Wpedantic -Wshadow -Wmissing-prototypes \
           -Wimplicit-fallthrough -Wformat=2 -Wvla -Wwrite-strings \
           -Wunreachable-code

ifneq ($(findstring clang,$(shell $(CC) --version 2>/dev/null)),)
  WARNINGS += -Wcomma
endif

OPTFLAGS ?= -O2 -g
CFLAGS    = -std=c17 $(WARNINGS) -Werror $(OPTFLAGS)
CPPFLAGS  = -Isrc -isystem vendor/termbox2 -DTB_OPT_ATTR_W=32
DEPFLAGS  = -MMD -MP

UNAME = $(shell uname -s)

VERSION   = 0.1.0
CPPFLAGS += -DPROCESSIK_VERSION=\"$(VERSION)\"

BUILD = build
BIN   = $(BUILD)/processik

SRC = $(wildcard src/*.c src/ui/*.c)
HDR = $(wildcard src/*.h src/platform/*.h src/ui/*.h)
ALL = $(wildcard src/*.c src/platform/*.c src/ui/*.c) $(HDR) \
      $(wildcard tests/*.c tests/support/*.[ch])

TEST_SRC     = $(wildcard tests/test_*.c)
TEST_SUPPORT = $(wildcard tests/support/*.c)

ifeq ($(UNAME),Darwin)
  SRC      += src/platform/darwin.c
  CPPFLAGS += -D_DARWIN_C_SOURCE
endif

ifeq ($(UNAME),Linux)
  SRC      += src/platform/linux.c
  CPPFLAGS += -D_DEFAULT_SOURCE
  TEST_SRC := $(filter-out tests/test_darwin.c,$(TEST_SRC))
  TEST_LIBS = -lm -lutil
endif

OBJ  = $(SRC:src/%.c=$(BUILD)/%.o)
LINT = $(filter-out src/ui/termbox.c,$(SRC)) $(TEST_SRC) $(TEST_SUPPORT)

LIB          = $(BUILD)/libprocessik.a
TEST_LIB     = $(BUILD)/tests/libsupport.a
TESTS        = $(TEST_SRC:tests/%.c=$(BUILD)/tests/%)
TEST_OBJ     = $(TEST_SUPPORT:tests/%.c=$(BUILD)/tests/%.o)
UNITY_OBJ    = $(BUILD)/unity/unity.o
UNITY_FLAGS  = -isystem vendor/unity -DUNITY_INCLUDE_DOUBLE
TEST_FLAGS   = $(UNITY_FLAGS) -DPROCESSIK_BIN=\"$(BIN)\"

DEP = $(OBJ:.o=.d) $(TEST_OBJ:.o=.d) $(TESTS:=.d)

PREFIX ?= /usr/local
BINDIR  = $(DESTDIR)$(PREFIX)/bin

CLANG_FORMAT = clang-format
CLANG_TIDY   = clang-tidy

# Homebrew's llvm doesn't put clang-tidy on the path
ifeq ($(shell command -v clang-tidy),)
  CLANG_TIDY = /opt/homebrew/opt/llvm/bin/clang-tidy
endif

LLVM_COV      = llvm-cov
LLVM_PROFDATA = llvm-profdata

ifeq ($(UNAME),Darwin)
  LLVM_COV      = xcrun llvm-cov
  LLVM_PROFDATA = xcrun llvm-profdata
endif

TIDY_FLAGS = -std=c17 $(WARNINGS) $(CPPFLAGS) $(TEST_FLAGS) \
             -D_FORTIFY_SOURCE=0

# clang-tidy needs to be told where the macOS headers live
ifeq ($(UNAME),Darwin)
  TIDY_FLAGS += -isysroot $(shell xcrun --show-sdk-path)
endif

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) $(OBJ) -o $@

$(BUILD)/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(LIB): $(filter-out $(BUILD)/main.o,$(OBJ))
	@rm -f $@
	$(AR) rcs $@ $^

$(BUILD)/tests/%.o: tests/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(TEST_FLAGS) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(UNITY_OBJ): vendor/unity/unity.c
	@mkdir -p $(@D)
	$(CC) $(UNITY_FLAGS) -std=c17 $(OPTFLAGS) -c $< -o $@

$(TEST_LIB): $(TEST_OBJ) $(UNITY_OBJ)
	@rm -f $@
	$(AR) rcs $@ $^

$(TESTS): %: %.o $(TEST_LIB) $(LIB)
	$(CC) $(LDFLAGS) $^ $(TEST_LIBS) -o $@

-include $(DEP)

run: $(BIN)
	./$(BIN)

DEBUG_BUILD = BUILD=$(BUILD)/debug \
	OPTFLAGS="-O0 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
	LDFLAGS="-fsanitize=address,undefined"

debug:
	$(MAKE) $(DEBUG_BUILD)

test:
	@$(MAKE) $(DEBUG_BUILD) run-tests

run-tests: $(BIN) $(TESTS)
	@failed=0; \
	for test in $(TESTS); do $$test || failed=1; done; \
	exit $$failed

COVERAGE_BUILD = BUILD=$(BUILD)/coverage \
	OPTFLAGS="-O0 -g -fprofile-instr-generate -fcoverage-mapping -D_FORTIFY_SOURCE=0" \
	LDFLAGS="-fprofile-instr-generate"

PROFILES     = $(BUILD)/profiles
PROFILE      = $(BUILD)/coverage.profdata
REPORT       = $(BUILD)/coverage.txt
REPORT_FLAGS = $(BIN) $(TESTS:%=-object %) -instr-profile=$(PROFILE) \
               -ignore-filename-regex="(tests|vendor)/"

coverage:
	@$(MAKE) $(COVERAGE_BUILD) run-coverage

run-coverage: $(BIN) $(TESTS)
	@rm -rf $(PROFILES)
	@LLVM_PROFILE_FILE=$(PROFILES)/%p.profraw $(MAKE) run-tests
	@$(LLVM_PROFDATA) merge -sparse $(PROFILES)/*.profraw -o $(PROFILE)
	@$(LLVM_COV) show $(REPORT_FLAGS) -show-instantiations=false \
		-format=html -output-dir=$(BUILD)/html
	@$(LLVM_COV) report $(REPORT_FLAGS) | tee $(REPORT)
	@awk '/^TOTAL/ { exit $$7 != "100.00%" || $$10 != "100.00%" }' $(REPORT)

install: $(BIN)
	install -d $(BINDIR)
	install -m 755 $(BIN) $(BINDIR)/processik

uninstall:
	rm -f $(BINDIR)/processik

format:
	$(CLANG_FORMAT) -i $(ALL)

lint:
	$(CLANG_TIDY) --quiet $(LINT) -- $(TIDY_FLAGS)

check: lint $(BIN)
	$(CLANG_FORMAT) --dry-run --Werror $(ALL)

clean:
	rm -rf $(BUILD)

.PHONY: all run debug test run-tests coverage run-coverage install uninstall format lint check clean
