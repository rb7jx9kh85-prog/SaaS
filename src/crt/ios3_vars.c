/* Globals normally provided by crt1.o (see ios3_crt.S). dyld fills them before main(). */
int NXArgc = 0;
const char **NXArgv = 0;
const char **environ = 0;
const char *__progname = "";
