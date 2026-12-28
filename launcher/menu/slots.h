#ifndef TWIST_SLOTS_H
#define TWIST_SLOTS_H
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

// Same naming as state_path in 2wist.c. Read metadata only, never the state itself.
struct slot_info { unsigned filled; int latest; time_t modified, dates[10]; };
static inline int slot_path(char *path, size_t capacity, const char *dir, const char *game, int i) {
    if(i<1 || i>10) return 0;
    const char *base=strrchr(game,'/');
    base=base?base+1:game;
    const char *end=strrchr(base,'.');
    int len=end?(int)(end-base):(int)strlen(base);
    char suffix[8]="";
    if(i>1) snprintf(suffix,sizeof suffix,".%d",i);
    int n=snprintf(path,capacity,"%s/%.*s%s.state",dir,len,base,suffix);
    return n>=0 && (size_t)n<capacity;
}
static inline struct slot_info slot_info_read(const char *home, const char *game) {
    char dir[512];
    struct slot_info result={0};
    if(snprintf(dir,sizeof dir,"%s/save",home)>=(int)sizeof dir) return result;
    for(int i=1;i<=10;i++){
        char path[1024];
        struct stat st;
        if(!slot_path(path,sizeof path,dir,game,i) || stat(path,&st) || !S_ISREG(st.st_mode) || st.st_size<=0) continue;
        result.dates[i-1]=st.st_mtime;
        result.filled |= 1u<<(i-1);
        if(!result.latest || st.st_mtime>result.modified) {
            result.latest=i;
            result.modified=st.st_mtime;
        }
    }
    return result;
}
#endif
