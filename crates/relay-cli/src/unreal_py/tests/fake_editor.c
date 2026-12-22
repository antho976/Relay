/* Stands in for UnrealEditor in tests/unreal_loop.rs: a program of that name, with the project open
 * on its command line, that answers Remote Control after FAKE_EDITOR_START ms and takes
 * FAKE_EDITOR_QUIT ms to close when Python asks it to. It runs no Python: it knows the scripts the
 * loop sends by the words in them. Every start is a line in <project>/Saved/starts. */
#include <arpa/inet.h>
#include <limits.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int ms(const char *name) { const char *v = getenv(name); return v ? atoi(v) : 0; }

int main(int argc, char **argv) {
    int port = 30010;
    const char *project = argc > 1 ? argv[1] : "";
    for (int i = 1; i < argc; i++) {
        const char *at = strstr(argv[i], "RemoteControlHttpServerPort=");
        if (at) port = atoi(at + 28);
    }
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s", project);
    char *slash = strrchr(path, '/');
    if (slash) *slash = 0;
    char library[PATH_MAX + 64], starts[PATH_MAX + 64], code[256] = "";
    snprintf(library, sizeof library, "%s/Binaries/Linux/libUnrealEditor-Game.so", path);
    snprintf(starts, sizeof starts, "%s/Saved/starts", path);
    FILE *f = fopen(library, "r");
    if (f) { size_t n = fread(code, 1, sizeof code - 1, f); code[n] = 0; fclose(f); }
    if ((f = fopen(starts, "a"))) { fprintf(f, "%d\n", getpid()); fclose(f); }
    usleep(1000 * ms("FAKE_EDITOR_START"));
    int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 16)) return 3;
    for (;;) {
        int c = accept(s, 0, 0);
        static char in[1 << 20];
        size_t n = 0;
        for (;;) {
            ssize_t r = read(c, in + n, sizeof in - 1 - n);
            if (r <= 0) break;
            n += r; in[n] = 0;
            char *body = strstr(in, "\r\n\r\n"), *length = strcasestr(in, "content-length:");
            if (body && (!length || n >= (size_t)(body + 4 - in) + atoi(length + 15))) break;
        }
        int quit = strstr(in, "quit_editor") != 0;
        char out[PATH_MAX + 512], said[PATH_MAX + 256] = "";
        if (strstr(in, "get_project_file_path")) snprintf(said, sizeof said, "RELAY_JSON:{\\\"project\\\":\\\"%s\\\"}", project);
        int size = snprintf(out, sizeof out, "{\"ReturnValue\":true,\"CommandResult\":\"None\",\"LogOutput\":[{\"Type\":\"Info\",\"Output\":\"%s\"}]}", quit ? "quitting" : said);
        dprintf(c, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s", size, out);
        close(c);
        if (quit) { close(s); usleep(1000 * ms("FAKE_EDITOR_QUIT")); return 0; }
    }
}
