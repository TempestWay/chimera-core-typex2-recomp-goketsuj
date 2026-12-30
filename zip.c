#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <zlib.h>

typedef uint32_t U;
typedef unsigned char B;
typedef struct {char name[128]; U offset, packed, size, crc, method;} Entry;
typedef struct {B *data; off_t pos, size;} Stream;
// The arcade board stores its settings on D:. Keep these files entirely
// in miniBox so both Movie replay and state restore see the same cabinet.
enum { SAVE_COUNT=64, SAVE_LIMIT=65536 };
typedef struct { char path[192]; B bytes[SAVE_LIMIT]; U length; } Save;
static Save saves[SAVE_COUNT];
static Save *cabinet(const char *path,int create){
    while(!strncmp(path,"./",2))path+=2;
    if(strncasecmp(path,"drive_d/save/",13)||strlen(path)>=sizeof saves[0].path||strstr(path,".."))return NULL;
    for(int i=0;i<SAVE_COUNT;i++){
        if(!strcasecmp(saves[i].path,path))return &saves[i];
        if(!*saves[i].path){
            if(!create)return NULL;
            strcpy(saves[i].path,path);
            return &saves[i];
        }
    }
    return NULL;
}
static Save *opened[256];
static Entry files[4096];
static int count;
static Stream handles[256];
static char archive[1024];
static U half(const B *p){return p[0]+256u*p[1];}
static U word(const B *p){return half(p)+(half(p+2)<<16);}
static int at(FILE *fp,U off,void *p,U n){
    return !fseek(fp,off,SEEK_SET) && fread(p,1,n,fp)==n;
}
static Entry *find(const char *name){
    while(!strncmp(name,"./",2))name+=2;
    for(int i=0;i<count;i++)if(!strcasecmp(files[i].name,name))return files+i;
    return NULL;
}
FILE *__real_fopen(const char*,const char*);
static int unpack(Entry *e,Stream *s){
    FILE *fp=__real_fopen(archive,"rb");
    if(!fp)return 0;
    B header[30],*src=NULL,*dst=NULL;
    int ok=0;
    if(!at(fp,e->offset,header,30)||word(header)!=0x04034b50)goto done;
    uint64_t pos=(uint64_t)e->offset+30+half(header+26)+half(header+28);
    src=malloc(e->packed+1);dst=malloc(e->size+1);
    if(!src||!dst||pos>UINT32_MAX||!at(fp,pos,src,e->packed))goto done;
    if(e->method==8){
        z_stream z={.next_in=src,.avail_in=e->packed,.next_out=dst,.avail_out=e->size+1};
        if(inflateInit2(&z,-15)!=Z_OK)goto done;
        int code=inflate(&z,Z_FINISH);
        inflateEnd(&z);
        if(code!=Z_STREAM_END||z.total_out!=e->size)goto done;
    }else if(e->packed==e->size)memcpy(dst,src,e->size);
    else goto done;
    if(crc32(0,dst,e->size)!=e->crc)goto done;
    *s=(Stream){dst,0,e->size};ok=1;
done:
    fclose(fp);free(src);if(!ok)free(dst);
    return ok;
}
int mount_zip(const char *path){
    if(strlen(path)>=sizeof archive)return 0;
    strcpy(archive,path);
    FILE *fp=__real_fopen(path,"rb");
    if(!fp)return 0;
    B tail[65557],head[46];
    int ok=0;
    fseek(fp,0,SEEK_END);
    long len=ftell(fp);
    if(len<22||len>INT32_MAX)goto done;
    int n=len>65557?65557:len;
    if(!at(fp,len-n,tail,n))goto done;
    int i=n-22;
    while(i>=0 && (word(tail+i)!=0x06054b50||i+22+half(tail+i+20)!=n))i--;
    if(i<0)goto done;
    U total=half(tail+i+10),dir=word(tail+i+16);
    uint64_t pos=dir;
    if(!total||total>4096)goto done;
    for(U j=0;j<total;j++){
        if(pos+46>len||!at(fp,pos,head,46)||word(head)!=0x02014b50)goto done;
        Entry *e=files+j;
        U l=half(head+28);
        if(!l||l>=sizeof e->name||fread(e->name,1,l,fp)!=l||memchr(e->name,0,l))goto done;
        e->name[l]=0;
        e->offset=word(head+42);e->size=word(head+24);e->packed=word(head+20);
        e->crc=word(head+16);e->method=half(head+10);
        if((half(head+8)&1)||(e->method!=0&&e->method!=8)||e->size>67108864||
           (uint64_t)e->offset+30+e->packed>dir||e->packed>67108864)goto done;
        pos+=46+l+half(head+30)+half(head+32);
    }
    count=total;
    Entry *exe=find("game.exe");
    Stream check;
    if(exe&&exe->size==5058560&&exe->crc==1190796430u&&find("data/chara/ah0.vsa")&&unpack(exe,&check)){
        free(check.data);ok=1;
    }
done:
    fclose(fp);return ok;
}
static ssize_t copy(Stream *s,void *p,size_t n,off_t pos){
    if(pos<0){errno=EINVAL;return -1;}
    if(pos>=s->size)return 0;
    if(n>(size_t)(s->size-pos))n=s->size-pos;
    memcpy(p,s->data+pos,n);return n;
}
static ssize_t take(void *arg,char *p,size_t n){
    Stream *s=arg;ssize_t r=copy(s,p,n,s->pos);
    if(r>0)s->pos+=r;
    return r;
}
static int seek(void *arg,off_t *pos,int whence){
    Stream *s=arg;
    off_t base=whence==SEEK_END?s->size:whence==SEEK_CUR?s->pos:0;
    if(whence<0||whence>2||*pos < -base||*pos>INT64_MAX-base){errno=EINVAL;return -1;}
    s->pos=(*pos+=base);return 0;
}
static int release(void *arg){
    Stream *s=arg;free(s->data);free(s);return 0;
}
FILE *__wrap_fopen(const char *path,const char *mode){
    Entry *e=find(path);
    if(!e||*mode!='r')return __real_fopen(path,mode);
    Stream *s=calloc(1,sizeof *s);
    if(!s||!unpack(e,s)){free(s);return NULL;}
    FILE *fp=fopencookie(s,"r",(cookie_io_functions_t){take,NULL,seek,release});
    if(!fp)release(s);
    return fp;
}
static Stream *handle(int fd){
    return fd>=10000&&fd<10256&&handles[fd-10000].data?handles+fd-10000:NULL;
}
int __real_open(const char*,int,...);
int __wrap_open(const char *path,int flags,...){
    Entry *e=find(path);
    Save *file=cabinet(path,0);
    if(file && (flags&O_CREAT) && (flags&O_EXCL)){errno=EEXIST;return -1;}
    if(!file && (flags&O_CREAT))file=cabinet(path,1);
    if(file){
        for(int i=0;i<256;i++)if(!handles[i].data){
            if(flags&O_TRUNC)file->length=0;
            opened[i]=file;
            handles[i]=(Stream){file->bytes,(flags&O_APPEND)?file->length:0,file->length};
            return 10000+i;
        }
        errno=EMFILE;return -1;
    }
    if(!e)return __real_open(path,flags,0644);
    for(int i=0;i<256;i++)if(!handles[i].data){
        Stream s;
        if(!unpack(e,&s)){errno=EIO;return -1;}
        if(handles[i].data){free(s.data);continue;}
        handles[i]=s;return 10000+i;
    }
    errno=EMFILE;return -1;
}
int __real_close(int);
int __wrap_close(int fd){
    Stream *s=handle(fd);if(!s)return __real_close(fd);
    if(opened[fd-10000])opened[fd-10000]=NULL;
    else free(s->data);
    *s=(Stream){0};return 0;
}
ssize_t __real_write(int,const void*,size_t);
ssize_t __real_pwrite(int,const void*,size_t,off_t);
ssize_t __wrap_pwrite(int fd,const void *p,size_t n,off_t pos){
    if(!handle(fd))return __real_pwrite(fd,p,n,pos);
    Save *file=opened[fd-10000];
    if(!file){errno=EROFS;return -1;}
    if(pos<0||pos>SAVE_LIMIT||n>SAVE_LIMIT-pos){errno=ENOSPC;return -1;}
    if(pos>file->length)memset(file->bytes+file->length,0,pos-file->length);
    memcpy(file->bytes+pos,p,n);
    if(pos+n>file->length)file->length=pos+n;
    for(int i=0;i<256;i++)if(opened[i]==file)handles[i].size=file->length;
    return n;
}
ssize_t __wrap_write(int fd,const void *p,size_t n){
    Stream *s=handle(fd);
    if(!s)return __real_write(fd,p,n);
    ssize_t w=__wrap_pwrite(fd,p,n,s->pos);
    if(w>0)s->pos+=w;
    return w;
}
ssize_t __real_read(int,void*,size_t);
ssize_t __wrap_read(int fd,void *p,size_t n){
    Stream *s=handle(fd);return s?take(s,p,n):__real_read(fd,p,n);
}
ssize_t __real_pread(int,void*,size_t,off_t);
ssize_t __wrap_pread(int fd,void *p,size_t n,off_t off){
    Stream *s=handle(fd);return s?copy(s,p,n,off):__real_pread(fd,p,n,off);
}
off_t __real_lseek(int,off_t,int);
off_t __wrap_lseek(int fd,off_t off,int w){
    Stream *s=handle(fd);return s?(seek(s,&off,w)?-1:off):__real_lseek(fd,off,w);
}
static int info(struct stat *st,off_t size){
    *st=(struct stat){.st_mode=S_IFREG|0444,.st_size=size,.st_nlink=1};return 0;
}
int __real_fstat(int,struct stat*);
int __wrap_fstat(int fd,struct stat *st){
    Stream *s=handle(fd);return s?info(st,s->size):__real_fstat(fd,st);
}
static int directory(const char *path){
    while(!strncmp(path,"./",2))path+=2;
    if(!*path||!strcmp(path,"."))return 1;
    size_t n=strlen(path);
    while(n&&path[n-1]=='/')n--;
    if(n>=sizeof files[0].name)return 0;
    if(!strcasecmp(path,"drive_d")||!strcasecmp(path,"drive_d/save")||
        (!strncasecmp(path,"drive_d/save/",13)&&!strchr(path+13,'.')))return 1;
    for(int i=0;i<count;i++)
        if(!strncasecmp(files[i].name,path,n)&&files[i].name[n]=='/')return 1;
    return 0;
}
int __wrap_stat(const char *path,struct stat *st){
    Entry *e=find(path);
    Save *file=cabinet(path,0);if(file)return info(st,file->length);
    if(e)return info(st,e->size);
    if(directory(path)){*st=(struct stat){.st_mode=S_IFDIR|0555,.st_nlink=2};return 0;}
    errno=ENOENT;return -1;
}
int __wrap_access(const char *path,int mode){
    struct stat st;
    if(cabinet(path,0))return 0;
    if(mode&W_OK){errno=EROFS;return -1;}
    return __wrap_stat(path,&st);
}
int __wrap_mkdir(const char *path,mode_t mode){errno=directory(path)?EEXIST:EROFS;return -1;}
int __wrap_unlink(const char *path){errno=EROFS;return -1;}
int __wrap_rename(const char *a,const char *b){errno=EROFS;return -1;}
#include <sys/statvfs.h>
int __wrap_statvfs(const char *path,struct statvfs *v){errno=ENOSYS;return -1;}
