#include <cassert>
#include <cstdio>
#include <cstring>

#include "kernellite_logic.h"

using namespace clickdeck::kernellite;

int main() {
    // 1. EnvTable & $VAR expansion
    EnvTable env;
    assert(env.set("APP", "ClickDeck"));
    char expanded[128]{};
    expandEnvVars("echo $APP ${HOME} $?", env, expanded, sizeof(expanded));
    assert(std::strcmp(expanded, "echo ClickDeck / 0") == 0);
    assert(env.unset("APP"));
    assert(std::strcmp(env.get("APP"), "") == 0);

    // 2. Tokenizer with quotes
    char line[] = "echo \"hello cardputer\" 'world' # comment";
    char* argv[8]{};
    size_t argc = tokenizeArgs(line, argv, 8);
    assert(argc == 3);
    assert(std::strcmp(argv[0], "echo") == 0);
    assert(std::strcmp(argv[1], "hello cardputer") == 0);
    assert(std::strcmp(argv[2], "world") == 0);

    // 3. Path canonicalizer
    char p[128]{};
    assert(canonicalizePath("/apps/games", "../os/./slate", p, sizeof(p)));
    assert(std::strcmp(p, "/apps/os/slate") == 0);
    assert(canonicalizePath("/apps", "../../..", p, sizeof(p)));
    assert(std::strcmp(p, "/") == 0);

    std::printf("KernelLite native tests: ALL PASSED\n");
    return 0;
}
