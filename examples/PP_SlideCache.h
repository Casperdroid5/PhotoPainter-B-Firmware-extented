#ifndef PP_SLIDE_CACHE_H
#define PP_SLIDE_CACHE_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define PP_CACHE_MAGIC 0x50503531u
#define PP_HASH_INIT 14695981039346656037ull
typedef struct {uint64_t folder_hash,list_hash;uint32_t magic,list_size;} PP_SlideCache;
uint64_t PP_HashBytes(uint64_t hash,const void *bytes,size_t n);
bool PP_CacheMatches(const PP_SlideCache *c,uint64_t folder,uint64_t list,uint32_t size);
#endif
