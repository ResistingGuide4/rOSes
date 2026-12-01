#include <string.h>

void* strcpy(char* restrict dstptr, const char* restrict srcptr) {
	memcpy(dstptr, srcptr, strlen(srcptr));
	return dstptr;
}