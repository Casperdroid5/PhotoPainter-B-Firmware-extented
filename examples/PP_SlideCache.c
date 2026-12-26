#include "PP_SlideCache.h"
uint64_t PP_HashBytes(uint64_t hash,const void *bytes,size_t n){
    const uint8_t *p=bytes;
    while(n--){hash^=*p++;hash*=1099511628211ull;}
    return hash;
}
bool PP_CacheMatches(const PP_SlideCache *c,uint64_t folder,uint64_t list,uint32_t size){
    return c->magic==PP_CACHE_MAGIC&&c->folder_hash==folder&&c->list_hash==list&&c->list_size==size;
}
