// Host test, isolated files only. Build alongside test_search.c (same dependencies).
#define _GNU_SOURCE
#include "name_entry.h"
#include "cover.h"
#include "gopts.h"
#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static void create(const char *path) {
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
    assert(fd>=0 && write(fd,"fixture",7)==7 && !close(fd));
}
static struct game *exact(const char *path) {
    for(int i=0;i<n_games;i++) if(!strcmp(games[i].path,path)) return games+i;
    return NULL;
}
int main(void) {
    char temp[]="/tmp/twist-manage-XXXXXX";
    assert(mkdtemp(temp) && !chdir(temp));
    strcpy(root,temp); snprintf(home,sizeof home,"%s/data/2wist",temp);
    const char *paths[]={"data","data/2wist","data/roms","data/roms/ps2","run","run/sd2","run/sd2/roms","run/sd2/roms/ps2","pcsx2","pcsx2/bios"};
    for(size_t i=0;i<sizeof paths/sizeof *paths;i++) assert(!mkdir(paths[i],0700));
    char one[160],two[160];
    snprintf(one,sizeof one,"%s/data/roms/ps2/Same.iso",temp);
    snprintf(two,sizeof two,"%s/run/sd2/roms/ps2/Same.iso",temp);
    create(one); create(two); create("data/2wist/Same.state");
    games_scan(); assert(n_games==2 && exact(one) && exact(two));
    struct name_entry e={0}; name_layout(&e,KOREAN);
    const char *keys[]={"ㅊ","ㅓ","ㅇ","ㄱ","ㅝ","ㄴ"," ","5"};
    for(int i=0;i<8;i++) name_put(&e,keys[i]);
    assert(!strcmp(e.text,"청권 5"));
    e.text[name_last(e.text)]=0; name_put(&e,"6");
    assert(game_display_name(exact(two),e.text));
    games_scan();
    assert(!strcmp(exact(two)->title,"청권 6") && !strcmp(exact(one)->title,"Same"));
    assert(game_display_name(exact(two),""));
    games_scan(); assert(!strcmp(exact(two)->title,"Same"));
    assert(!rename(two,"moved") && !symlink(one,two));
    assert(game_delete_file(exact(two))<0 && !access(one,F_OK));
    assert(!unlink(two)); create(two);
    assert(game_delete_file(exact(two))<0);
    assert(!unlink(two) && !rename("moved",two));
    assert(game_delete_file(exact(two))==1 && access(two,F_OK)!=0);
    assert(!access(one,F_OK) && !access("data/2wist/Same.state",F_OK));
    games_scan(); assert(n_games==1 && exact(one));
    create("pcsx2/bios/Test.BIN"); create("pcsx2/bios/one.bin"); create("pcsx2/bios/x.NVM");
    assert(!strcmp(bios_next(temp,"auto",1),"Test.BIN"));
    assert(!strcmp(bios_next(temp,"Test.BIN",1),"one.bin"));
    assert(!strcmp(bios_next(temp,"one.bin",1),"auto"));
    assert(!strcmp(bios_next(temp,"auto",-1),"one.bin"));
    int core=0,advanced=0;
    for(int i=0;i<GOPTS;i++) {
        core+=!strncmp(gopts[i].key,"armsx2_",7);
        advanced+=gopt_sub(i)==SUB_ADVANCED;
        assert(gopt_index(i,gopts[i].def)>=0);
        for(int j=0;j<GOPT_VALUES && gopts[i].val[j];j++) {
            const char *v=gopts[i].val[j];
            assert(gopts[i].word[j] && gopt_index(i,v)==j);
            assert(!strcmp(v,gopt_next(i,gopt_next(i,v,1),-1)));
        }
    }
    assert(core==27 && advanced==17);
    // Covers: the one that is shown goes, only that one, and it does not come back by itself
    struct game *g=exact(one); char p[COVER_PATH],got[200],own[200];
    assert(!mkdir("data/2wist/covers",0700) && !mkdir("data/2wist/covers/got",0700));
    strcpy(g->number,"SLUS-90001"); assert(cover_missing(g) && cover_delete(g,"")<0);
    snprintf(got,sizeof got,"%s/covers/got/SLUS-90001.jpg",home); snprintf(own,sizeof own,"%s/covers/SLUS-90001.png",home);
    create(got); create(own); covers_list();
    assert(!strcmp(cover_path(g,p,sizeof p),own) && !cover_got(own) && cover_got(got) && cover_delete(g,got)<0);
    assert(cover_delete(g,own)==1 && access(own,F_OK) && !access(got,F_OK) && !cover_dropped(g->number));
    assert(!strcmp(cover_path(g,p,sizeof p),got) && !unlink(got) && !symlink(one,got) && cover_delete(g,got)<0 && !access(one,F_OK));
    assert(!unlink(got)); create(got);
    assert(cover_delete(g,got)==1 && access(got,F_OK) && !*cover_path(g,p,sizeof p) && cover_missing(g) && cover_dropped(g->number));
    saves_finish(); FILE *f=fopen("data/2wist/list/no-cover.txt","r"); char l[40]=""; assert(f && fgets(l,sizeof l,f) && !strcmp(l,"SLUS-90001\n") && !fclose(f));
    create(got); cover_add(g->number); assert(!cover_dropped(g->number) && !strcmp(cover_path(g,p,sizeof p),got)); saves_finish();
    assert(!unlink(got) && !unlink("data/2wist/list/no-cover.txt") && !rmdir("data/2wist/list") && !rmdir("data/2wist/covers/got") && !rmdir("data/2wist/covers"));
    assert(!unlink(one) && !unlink("data/2wist/Same.state") && !unlink("data/2wist/display-names.txt"));
    assert(!unlink("pcsx2/bios/Test.BIN") && !unlink("pcsx2/bios/one.bin") && !unlink("pcsx2/bios/x.NVM"));
    for(int i=(int)(sizeof paths/sizeof *paths)-1;i>=0;i--) assert(!rmdir(paths[i]));
    assert(!chdir("/") && !rmdir(temp));
    puts("SD1 + SD2, title edit/reset, safe deletion of games and covers, BIOS, all 27 core keys passed");
}
