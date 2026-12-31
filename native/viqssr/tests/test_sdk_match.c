/* Exercise the actual SDK matching and cache path using synthetic game files. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <utime.h>
#define QS_SANDBOX_ROOT "src/obj/sdk-sandbox"
#define QS_SDK_DIR "src/obj/sdk-cache"
static char sdk_log[2048];
static void lg(const char *fmt,...) {
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(sdk_log,sizeof sdk_log,fmt,ap);
    va_end(ap);
}
#include "qssr/sdk_match.h"
struct qs_route { uint32_t site; uint8_t size,before[19],after[19]; };
#include "qssr_code.h"

struct sdk_mock_table {
    struct qs_dyn tags[8];
    struct qs_sym symbols[QS_EXPORT_COUNT];
    char name[32],ids[QS_EXPORT_COUNT][16];
};
struct sdk_mock_param { uint64_t size; uint32_t magic,version; struct qs_sdk_pair pair; uint64_t reserved; };
struct sdk_mock_module {
    struct qs_self_header self;
    struct qs_self_segment segments[2];
    struct qs_elf_header elf;
    struct qs_phdr ph[4];
    uint8_t code[0x1000];
    struct { struct sdk_mock_table table; struct sdk_mock_param param; } meta;
};
static const char *original="src/obj/sdk-original.prx";
static const char *eboot=QS_SANDBOX_ROOT "/PPSA38500_000/app0/eboot.bin";
static const char *libc_path=QS_SANDBOX_ROOT "/PPSA38500_000/app0/sce_module/libc.prx";
static const char *second=QS_SANDBOX_ROOT "/PPSA38500_001/app0/eboot.bin";

static void directory(const char *path) { assert(!mkdir(path,0700) || errno==EEXIST); }
static void write_bytes(const char *path,const void *data,size_t n) {
    FILE *f=fopen(path,"wb");
    assert(f && fwrite(data,1,n,f)==n && !fclose(f));
}
static void reset_files(void) {
    unlink(eboot); unlink(libc_path); unlink(second);
    unlink(QS_SDK_MODULE_PATH); unlink(QS_SDK_MODULE_PATH ".tmp");
    rmdir(QS_SDK_DIR); unlink(QS_SDK_DIR);
    sdk_log[0]=0;
}
static void raw_parameter(const char *path,uint32_t kind,struct qs_sdk_pair words) {
    struct {
        struct qs_elf_header elf;
        struct qs_phdr ph;
        uint8_t param[0x60];
    } data={0};
    data.elf=(struct qs_elf_header){.ident="\177ELF\2\1",.machine=62,.phoff=sizeof data.elf,
                                  .phsize=sizeof data.ph,.count=1};
    unsigned size=kind==0x61000001u ? 0x60 : 0x20;
    data.ph=(struct qs_phdr){.type=kind,.offset=offsetof(__typeof__(data),param),.filesz=size};
    uint64_t length=size;
    uint32_t magic=kind==0x61000001u ? 0x4942524fu : 0x3c13f4bfu;
    memcpy(data.param,&length,8); memcpy(data.param+8,&magic,4); memcpy(data.param+16,&words,8);
    write_bytes(path,&data,sizeof data);
}

static void module_fixture(struct qs_sdk_pair words,int moved,struct qs_module_info *info) {
    struct sdk_mock_module data={0};
    data.self=(struct qs_self_header){.magic=0xeef51454u,.size=sizeof data,.count=2};
    data.segments[0]=(struct qs_self_segment){0x800,offsetof(struct sdk_mock_module,code),sizeof data.code,sizeof data.code};
    data.segments[1]=(struct qs_self_segment){0x100800,offsetof(struct sdk_mock_module,meta),sizeof data.meta,sizeof data.meta};
    data.elf=(struct qs_elf_header){.ident="\177ELF\2\1",.type=0xfe18,.machine=62,.phoff=sizeof data.elf,
                                  .phsize=sizeof data.ph[0],.count=4};
    const uint64_t va=0x2000;
    data.ph[0]=(struct qs_phdr){.type=1,.flags=1,.filesz=sizeof data.code};
    data.ph[1]=(struct qs_phdr){.type=1,.va=va,.filesz=sizeof data.meta};
    data.ph[2]=(struct qs_phdr){.type=2,.va=va,.filesz=sizeof data.meta.table.tags};
    data.ph[3]=(struct qs_phdr){.type=0x61000002,.va=va+sizeof data.meta.table,.filesz=sizeof data.meta.param};
    data.meta.param=(struct sdk_mock_param){0x20,0x3c13f4bf,3,words,0};
    const struct qs_dyn tags[]={
        {5,va+offsetof(struct sdk_mock_table,name)}, {10,sizeof data.meta.table.name+sizeof data.meta.table.ids},
        {6,va+offsetof(struct sdk_mock_table,symbols)}, {11,sizeof(struct qs_sym)},
        {0x6100003f,sizeof data.meta.table.symbols}, {0x61000043,0x020100000000ull},
        {0x61000047,0x3000100000000ull}, {0,0}
    };
    memcpy(data.meta.table.tags,tags,sizeof tags);
    memcpy(data.meta.table.name,QS_MODULE_NAME,sizeof QS_MODULE_NAME);
#define SDK_ID(field,nid,offset) nid "#D#A",
    const char ids[][16]={QS_PSML_EXPORTS(SDK_ID)};
#undef SDK_ID
    memcpy(data.meta.table.ids,ids,sizeof ids);
    for (unsigned i=0;i<QS_EXPORT_COUNT;i++)
        data.meta.table.symbols[i]=(struct qs_sym){sizeof data.meta.table.name+i*16,0x12,3,3,
                                                 qs_reference.rva[i]+(i==QS_IDX_dispatch ? moved : 0),16};
    write_bytes(original,&data,sizeof data);
    assert(qs_verify_module(original,QS_MODULE_BYTES,qs_module_sha256,info)==QS_FILE_UNTESTED);
}

static void compare_files(const char *source,struct qs_sdk_pair target,const struct qs_offsets *offsets) {
    FILE *a=fopen(source,"rb"),*b=fopen(QS_SDK_MODULE_PATH,"rb");
    assert(a && b && !fseek(a,0,SEEK_END));
    long length=ftell(a);
    struct qs_sdk_param parameter,copy;
    assert(length>0 && qs_sdk_parameters(a,length,0x61000002u,&parameter));
    assert(qs_sdk_parameters(b,length,0x61000002u,&copy) && qs_sdk_same(copy.words,target));
    assert(!fseek(a,0,SEEK_SET) && !fseek(b,0,SEEK_SET));
    for (long i=0;i<length;i++) {
        int x=fgetc(a),y=fgetc(b);
        assert(x!=EOF && y!=EOF);
        if ((uint64_t)i<parameter.offset || (uint64_t)i>=parameter.offset+8) assert(x==y);
    }
    assert(fgetc(a)==EOF && fgetc(b)==EOF);
    struct qs_offsets actual;
    assert(qs_prx_offsets(b,length,&actual) && !memcmp(&actual,offsets,sizeof actual));
    fclose(a); fclose(b);
}

int main(int argc,char **argv) {
    directory("src/obj"); directory(QS_SANDBOX_ROOT);
    directory(QS_SANDBOX_ROOT "/PPSA38500_000");
    directory(QS_SANDBOX_ROOT "/PPSA38500_000/app0");
    directory(QS_SANDBOX_ROOT "/PPSA38500_000/app0/sce_module");
    directory(QS_SANDBOX_ROOT "/PPSA38500_001");
    directory(QS_SANDBOX_ROOT "/PPSA38500_001/app0");
    reset_files();
    struct qs_sdk_pair old={0x13090001,0x12000064},target={0x09040001,0x04000031};
    struct qs_module_info info,initial;
    module_fixture(old,0,&initial); info=initial;
    assert(qs_sdk_select("PPSA38500",original,&info)==original);
    assert(!memcmp(&info,&initial,sizeof info) && access(QS_SDK_MODULE_PATH,F_OK));
    puts("Missing host parameters preserve the original load path");

    raw_parameter(eboot,0x61000001u,target);
    raw_parameter(libc_path,0x61000002u,(struct qs_sdk_pair){0x08540001,0x03000038});
    assert(!strcmp(qs_sdk_select("PPSA38500",original,&info),QS_SDK_MODULE_PATH));
    compare_files(original,target,&initial.offsets);
    assert(!memcmp(&info.offsets,&initial.offsets,sizeof info.offsets));
    struct stat permissions;
    assert(!stat(QS_SDK_MODULE_PATH,&permissions) && (permissions.st_mode&0777)==0755);
    assert(!stat(QS_SDK_DIR,&permissions) && (permissions.st_mode&0777)==0755);
    struct qs_module_info original_after;
    assert(qs_verify_module(original,QS_MODULE_BYTES,qs_module_sha256,&original_after)==QS_FILE_UNTESTED);
    assert(!memcmp(initial.sha256,original_after.sha256,32));
    puts("Process SDK preferred over libc, exactly two fields changed, original and eight exports preserved");

    const struct utimbuf old_time={1,1};
    assert(!utime(QS_SDK_MODULE_PATH,&old_time));
    assert(!chmod(QS_SDK_MODULE_PATH,0600) && !chmod(QS_SDK_DIR,0700));
    info=initial;
    assert(!strcmp(qs_sdk_select("PPSA38500",original,&info),QS_SDK_MODULE_PATH));
    struct stat st;
    assert(!stat(QS_SDK_MODULE_PATH,&st) && st.st_mtime==1);
    assert((st.st_mode&0777)==0755);
    assert(!stat(QS_SDK_DIR,&st) && (st.st_mode&0777)==0755);
    assert(strstr(sdk_log,"verified cached copy"));
    write_bytes(QS_SDK_MODULE_PATH,"corrupt",7);
    info=initial;
    assert(!strcmp(qs_sdk_select("PPSA38500",original,&info),QS_SDK_MODULE_PATH));
    compare_files(original,target,&initial.offsets);
    puts("Executable permissions set on new and cached copies, cache reused and stale cache regenerated");

    info=initial; info.sha256[0]^=1;
    assert(qs_sdk_select("PPSA38500",original,&info)==NULL);
    module_fixture(target,0,&info);
    assert(qs_sdk_select("PPSA38500",original,&info)==original);
    assert(strstr(sdk_log,"already matches"));
    module_fixture(old,0,&info);
    unlink(eboot);
    raw_parameter(libc_path,0x61000002u,target);
    assert(!strcmp(qs_sdk_select("PPSA38500",original,&info),QS_SDK_MODULE_PATH));
    assert(strstr(sdk_log,"cached copy") || strstr(sdk_log,"validated copy"));
    compare_files(original,target,&initial.offsets);
    puts("Changed source rejected, matching metadata unchanged, libc fallback matched");

    raw_parameter(eboot,0x61000001u,target);
    raw_parameter(second,0x61000001u,(struct qs_sdk_pair){0x09040001,0x07000038});
    info=initial;
    assert(qs_sdk_select("PPSA38500",original,&info)==original);
    unlink(eboot);
    info=initial;
    assert(!strcmp(qs_sdk_select("PPSA38500",original,&info),QS_SDK_MODULE_PATH));
    compare_files(original,(struct qs_sdk_pair){0x09040001,0x07000038},&initial.offsets);
    puts("Conflicting mounts fall back to the original, alternate sandbox suffix found");

    reset_files();
    raw_parameter(eboot,0x61000001u,target);
    write_bytes(QS_SDK_DIR,"file",4);
    info=initial;
    assert(qs_sdk_select("PPSA38500",original,&info)==original);
    assert(access(QS_SDK_MODULE_PATH ".tmp",F_OK));
    reset_files();
    raw_parameter(eboot,0x61000001u,target);
    module_fixture(old,0x40,&info);
    struct qs_offsets moved=info.offsets;
    assert(!strcmp(qs_sdk_select("PPSA38500",original,&info),QS_SDK_MODULE_PATH));
    compare_files(original,target,&moved);
    assert(info.offsets.rva[QS_IDX_dispatch]==0x180);
    puts("Write failure preserves original load path, alternate public export addresses retained");

    FILE *bad=tmpfile();
    assert(bad);
    uint8_t bytes[64]={0};
    assert(fwrite(bytes,1,sizeof bytes,bad)==sizeof bytes);
    struct qs_sdk_param p;
    assert(!qs_sdk_parameters(bad,sizeof bytes,0x61000001u,&p));
    fclose(bad);
    if (argc==2) {
        reset_files();
        raw_parameter(eboot,0x61000001u,target);
        assert(qs_verify_module(argv[1],QS_MODULE_BYTES,qs_module_sha256,&info)==QS_FILE_OK);
        assert(!strcmp(qs_sdk_select("PPSA38500",argv[1],&info),QS_SDK_MODULE_PATH));
        compare_files(argv[1],target,&qs_reference);
        static const uint8_t expected[32]={0xc3,0x86,0xa4,0xb2,0x46,0x22,0x6c,0x14,0x61,0x1b,0x22,0xd9,0x8c,0x57,0x8f,0xe1,
                                         0xbb,0xbd,0x2b,0x3a,0x83,0xbd,0x8b,0x1c,0x83,0xca,0x04,0x85,0xfd,0x84,0x87,0x8b};
        assert(!memcmp(info.sha256,expected,32));
        assert(qs_verify_module(argv[1],QS_MODULE_BYTES,qs_module_sha256,&original_after)==QS_FILE_OK);
        puts("Real reference PRX reproduced published c386a4b2 checksum, original hash unchanged");
    }
    reset_files(); unlink(original);
    puts("SDK matching tests passed");
    return 0;
}
