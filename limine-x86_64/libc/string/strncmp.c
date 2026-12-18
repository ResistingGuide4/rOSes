#include <string.h>

int strncmp(const char* a, const char* b, size_t size) {
	for (size_t i = 0; i < size; i++) {
		if (a[i] == '\0' || b[i] == '\0') {
			return 0;
		}
		if (a[i] < b[i])
			return -1;
		else if (b[i] < a[i])
			return 1;
	}
	return 0;
}
