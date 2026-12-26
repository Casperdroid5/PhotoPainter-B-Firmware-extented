#ifndef FF_STUB_H
#define FF_STUB_H
#include <stdio.h>
#include <sys/stat.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
typedef unsigned UINT;
typedef int FRESULT;
typedef struct {FILE *file;long size;} FIL;
typedef struct {uint32_t fsize;uint16_t fdate,ftime;uint8_t fattrib;} FILINFO;
#define FR_OK 0
#define FR_NO_FILE 1
#define FR_EXIST 2
#define FR_DISK_ERR 3
#define FA_READ 1
#define FA_WRITE 2
#define FA_CREATE_ALWAYS 8
#define AM_DIR 16
static inline FRESULT f_open(FIL *f,const char *path,int flags){
    f->file=fopen(path,(flags&FA_WRITE)?"wb":"rb");if(!f->file)return FR_NO_FILE;
    fseek(f->file,0,SEEK_END);f->size=ftell(f->file);rewind(f->file);return 0;
}
static inline FRESULT f_read(FIL *f,void *buf,UINT n,UINT *br){
    *br=fread(buf,1,n,f->file);return ferror(f->file)?FR_DISK_ERR:0;
}
static inline FRESULT f_write(FIL *f,const void *buf,UINT n,UINT *bw){
    *bw=fwrite(buf,1,n,f->file);return ferror(f->file)?FR_DISK_ERR:0;
}
static inline long f_size(FIL *f){return f->size;}
static inline long f_tell(FIL *f){return ftell(f->file);}
static inline int f_eof(FIL *f){return ftell(f->file)>=f->size;}
static inline int f_error(FIL *f){return ferror(f->file);}
static inline char *f_gets(char *s,int n,FIL *f){return fgets(s,n,f->file);}
static inline FRESULT f_lseek(FIL *f,long offset){return fseek(f->file,offset,SEEK_SET);}
static inline FRESULT f_close(FIL *f){return fclose(f->file);}
static inline FRESULT f_sync(FIL *f){return fflush(f->file);}
static inline FRESULT f_mkdir(const char *p){return mkdir(p,0700)==0?FR_OK:errno==EEXIST?FR_EXIST:FR_DISK_ERR;}
static inline FRESULT f_unlink(const char *p){return unlink(p)==0?FR_OK:errno==ENOENT?FR_NO_FILE:FR_DISK_ERR;}
static inline FRESULT f_rename(const char *a,const char *b){return rename(a,b)==0?FR_OK:FR_DISK_ERR;}
static inline FRESULT f_stat(const char *p,FILINFO *i){
    struct stat s;if(stat(p,&s))return FR_NO_FILE;
    i->fsize=s.st_size;i->fdate=(uint16_t)(s.st_mtime>>16);i->ftime=(uint16_t)s.st_mtime;
    i->fattrib=S_ISDIR(s.st_mode)?AM_DIR:0;return FR_OK;
}
#endif
