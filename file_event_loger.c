#define _XOPEN_SOURCE 500
#define _GNU_SOURCE // for dprintf

#include <ftw.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>

#define EVENT_BUF_LEN (1024 * (sizeof(struct inotify_event) + 16))

int inotify_fd;
int log_fd;

int add_watch_callback(const char *pathname, const struct stat *st, int typeflag, struct FTW *ftwbuf) {
    if (typeflag == FTW_D) { // Watch only directories
        int wd = inotify_add_watch(inotify_fd, pathname, IN_CREATE | IN_DELETE | IN_MODIFY | IN_MOVED_FROM | IN_MOVED_TO);
        if (wd == -1) {
            fprintf(stderr, "Failed to watch %s: %s\n", pathname, strerror(errno));
        } else {
            dprintf(log_fd, "Watching directory: %s\n", pathname);
        }
    }
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <dir>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    log_fd = open("/home/gamma/ctests/log.txt", O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644);
    if (log_fd == -1) {
        perror("open");
        exit(EXIT_FAILURE);
    }

    inotify_fd = inotify_init1(IN_NONBLOCK);
    if (inotify_fd == -1) {
        perror("inotify_init");
        exit(EXIT_FAILURE);
    }

    if (nftw(argv[1], add_watch_callback, 10, FTW_PHYS) == -1) {
        perror("nftw");
        exit(EXIT_FAILURE);
    }

    char buf[EVENT_BUF_LEN];
    ssize_t len;

    printf("Monitoring changes. Press Ctrl+C to stop.\n");

    while (1) {
        len = read(inotify_fd, buf, sizeof(buf));

        if (len <= 0) {
            sleep(1);
            continue;
        }

        for (char *ptr = buf; ptr < buf + len; ) {
            struct inotify_event *event = (struct inotify_event *) ptr;

            if (event->len) {
                if (event->mask & IN_CREATE)
                    dprintf(log_fd, "Created: %s\n", event->name);
                if (event->mask & IN_DELETE)
                    dprintf(log_fd, "Deleted: %s\n", event->name);
                if (event->mask & IN_MODIFY)
                    dprintf(log_fd, "Modified: %s\n", event->name);
                if (event->mask & IN_MOVED_FROM)
                    dprintf(log_fd, "Moved from: %s\n", event->name);
                if (event->mask & IN_MOVED_TO)
                    dprintf(log_fd, "Moved to: %s\n", event->name);
            }

            ptr += sizeof(struct inotify_event) + event->len;
        }
    }

    close(inotify_fd);
    close(log_fd);
    return 0;
}
