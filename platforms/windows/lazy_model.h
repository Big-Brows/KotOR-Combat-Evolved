// Lossless portable MDL/MDX storage. Normal files pass through unchanged.
#pragma once
#include <stdio.h>
#ifdef __cplusplus
extern "C" {
#endif
// Takes ownership of input, including on failure. path is the resolved host path.
FILE* k1_lazy_model_open(FILE* input, const char* path);
#ifdef __cplusplus
}
#endif
