// The program of the macOS app: starts Resources/AppRun. The same for every game.
// A script cannot take its place: the signature of a program lies in the file itself, that of a script in attributes that a plain ZIP loses.
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    char executable[PATH_MAX], path[PATH_MAX];
    uint32_t size = sizeof executable;
    const char script[] = "/../Resources/AppRun";
    char *slash = !_NSGetExecutablePath(executable, &size) && realpath(executable, path) ? strrchr(path, '/') : NULL;
    if (!slash || (size_t)(slash - path) + sizeof script > sizeof path) {
        fputs("The app cannot find its own folder\n", stderr);
        return 1;
    }
    memcpy(slash, script, sizeof script);
    char **args = calloc((size_t)argc + 2, sizeof *args);
    if (!args) return 1;
    args[0] = "/bin/sh";
    args[1] = path;
    for (int i = 1; i < argc; ++i) args[i + 1] = argv[i];
    execv(args[0], args);
    perror("/bin/sh");
    return 1;
}
