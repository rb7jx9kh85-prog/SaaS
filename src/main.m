#import <UIKit/UIKit.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#import "FMTuner.h"

/* Launch breadcrumbs: stderr (visible when the app is started from a terminal) and
 * /var/mobile/Media/FMRadio3GS/launch.log, so that a crash can be located on the device. */
void FMTrace(const char *step) {
    char line[160];
    int fd, n = snprintf(line, sizeof line, "FMRadio3GS 0.1.2: %s\n", step);
    if (n <= 0) return;
    if (n >= (int)sizeof line) n = (int)sizeof line - 1;
    write(2, line, (size_t)n);
    fd = open("/var/mobile/Media/FMRadio3GS/launch.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd >= 0) { write(fd, line, (size_t)n); close(fd); }
}

int main(int argc, char *argv[]) {
    NSAutoreleasePool *pool;
    int ret;
    FMTrace("main: dyld OK, entrée dans main()");
    pool = [[NSAutoreleasePool alloc] init];
    ret = UIApplicationMain(argc, argv, nil, @"FMAppDelegate");
    [pool release];
    return ret;
}
