/* strerror.c - messages for Linux error numbers */
#include <string.h>
#include "internal.h"

static const char *const messages[] = {
    "Success", "Operation not permitted", "No such file or directory",
    "No such process", "Interrupted system call", "Input/output error",
    "No such device or address", "Argument list too long",
    "Exec format error", "Bad file descriptor", "No child processes",
    "Resource temporarily unavailable", "Cannot allocate memory",
    "Permission denied", "Bad address", "Block device required",
    "Device or resource busy", "File exists", "Invalid cross-device link",
    "No such device", "Not a directory", "Is a directory",
    "Invalid argument", "Too many open files in system",
    "Too many open files", "Inappropriate ioctl for device",
    "Text file busy", "File too large", "No space left on device",
    "Illegal seek", "Read-only file system", "Too many links",
    "Broken pipe", "Numerical argument out of domain",
    "Numerical result out of range", "Resource deadlock avoided",
    "File name too long", "No locks available", "Function not implemented",
    "Directory not empty", "Too many levels of symbolic links"
};

char *strerror(int n)
{
    static char other[40];

    if (n >= 0 && n < (int)(sizeof messages / sizeof messages[0]))
        return (char *)messages[n];
    if (n == 75)
        return "Value too large for defined data type";
    sprintf(other, "Unknown error %d", n);
    return other;
}

void perror(const char *s)
{
    int e;

    e = errno;
    if (s && *s)
        fprintf(stderr, "%s: %s\n", s, strerror(e));
    else
        fprintf(stderr, "%s\n", strerror(e));
}
