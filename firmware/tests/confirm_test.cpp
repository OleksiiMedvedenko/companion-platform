// Build with -Imocks. One process per scenario resets one-shot globals.
#include "../KoKoH1/src/H1FlashGuard.cpp"
#include <cassert>
#include <cstdlib>
using namespace koko::h1;
esp_partition_t target{0xd000,8192,4096,false,false};
esp_partition_t other{0x9000,16384,4096,false,false};
int mode,erases,writes,task;
TaskHandle_t xTaskGetCurrentTaskHandle(){return &task;}
Review koko::h1::inspectOta(){
    if (mode==1) return Review::blocked;
    return mode==2 || (writes && mode!=11) ? Review::alreadyValid : Review::trial;
}
const esp_partition_t* esp_partition_find_first(int,int,const char*){return mode==3 ? &other : &target;}
int esp_partition_read(const esp_partition_t*,size_t pos,void* b,size_t n){
    assert(pos>=4128 && pos+n<=8192);
    memset(b,mode==4?0:255,n);
    return mode==5;
}
extern "C" int __real_esp_partition_erase_range(const esp_partition_t* p,size_t off,size_t n){
    assert(p==&target && off==4096 && n==4096 && ++erases==1);
    return mode==8;
}
extern "C" int __real_esp_partition_write(const esp_partition_t* p,size_t off,const void* src,size_t n){
    assert(p==&target && off==4096 && n==32 && erases==1 && ++writes==1);
    assert(static_cast<const Record*>(src)->state==2);
    return mode==10;
}
int esp_ota_mark_app_valid_cancel_rollback(){
    Record b{2,{},2,0x55f63774};
    memset(b.label,255,20);
    if(mode==12) return __wrap_esp_partition_write(&target,4096,&b,32);
    if(mode==13) return __wrap_esp_partition_write_raw(&target,4096,&b,32);
    int rc=__wrap_esp_partition_erase_range(mode==6?&other:&target,mode==7?0:4096,4096);
    if(rc) return rc;
    if(mode==9) b.state=1;
    if(mode==14) return __wrap_esp_partition_erase_range(&target,4096,4096);
    if(mode==15) b.sequence=1;
    if(mode==16) b.crc=0;
    if(mode==17) b.label[0]=0;
    return __wrap_esp_partition_write(&target,mode==18?0:4096,&b,mode==19?31:32);
}
int main(int argc,char** argv){
    mode=argc==2?atoi(argv[1]):0;
    Consent c;
    for(unsigned t=0;t<5000;t+=40) assert(!c.poll(t,true,true,true));
    assert(!c.poll(5000,true,false,false));
    assert(!c.poll(5040,true,true,true));
    assert(!c.poll(6040,true,false,false));
    assert(!c.poll(6080,true,false,false));
    for(unsigned t=6120;t<10120;t+=40) assert(!c.poll(t,true,true,true));
    assert(c.poll(10120,true,false,false));
    assert(!c.poll(10160,true,false,false));
    assert(__wrap_esp_partition_erase_range(&target,4096,4096)!=0);
    if(mode!=20) __wrap_nvs_flash_init();
    assert(confirmOnce()==(mode==0));
    assert(!confirmOnce());
    assert(__wrap_esp_partition_erase_range(&target,4096,4096)!=0);
    assert(writes==(mode==0 || mode==10 || mode==11));
    assert(erases==(mode==0 || (mode>=8 && mode<=11) || (mode>=14 && mode<=19)));
}
