#pragma once
#include <webp/encode.h>

// Caller initializes and clears the writer, even on failure.
int png_to_webp(const unsigned char *data,size_t len,WebPMemoryWriter *out);
