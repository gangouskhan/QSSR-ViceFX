#pragma once
#include <stdio.h>
#include <unistd.h>
/* Some firmware libc export sets omit putchar. Use the existing write import. */
extern "C" int putchar(int c) {
    const unsigned char byte=(unsigned char)c;
    return write(STDOUT_FILENO,&byte,1)==1 ? (int)byte : EOF;
}
