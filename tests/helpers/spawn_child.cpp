#include <fcntl.h>
#include <sys/types.h>
#include <unistd.h>

#include <cstdio>

// Usage: spawn_child <pid-file> <marker-file>
//
// Forks a child that, after a short delay, creates <marker-file>. The parent
// records the child pid in <pid-file> and then sleeps forever. Used to verify
// that timeout handling terminates the entire process group.
int main(int argc, char** argv) {
    if (argc < 3)
        return 2;

    const char* pid_path = argv[1];
    const char* marker_path = argv[2];

    const pid_t pid = ::fork();

    if (pid < 0)
        return 3;

    if (pid == 0) {
        ::sleep(1);

        const int fd = ::open(marker_path, O_CREAT | O_WRONLY | O_TRUNC, 0644);

        if (fd >= 0) {
            const char marker = 'x';
            ::write(fd, &marker, 1);
            ::close(fd);
        }

        ::_exit(0);
    }

    if (FILE* file = std::fopen(pid_path, "w")) {
        std::fprintf(file, "%d\n", static_cast<int>(pid));
        std::fclose(file);
    }

    for (;;)
        ::pause();
}
