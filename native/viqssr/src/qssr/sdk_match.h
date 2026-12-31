/* Match readable SDK metadata in a separate PSML copy to the mounted game.
   The renderer and its public export checks keep using their existing ABI. */
#pragma once
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "verify.h"

#ifndef QS_SANDBOX_ROOT
#define QS_SANDBOX_ROOT "/mnt/sandbox"
#endif

struct qs_sdk_pair { uint32_t abi,sdk; };
struct qs_sdk_param { uint64_t offset; struct qs_sdk_pair words; };
struct qs_sdk_host { struct qs_sdk_pair words; char path[256]; };
_Static_assert(sizeof(struct qs_sdk_pair)==8,"SDK metadata is two u32 words");

static int qs_sdk_read(FILE *f,uint64_t length,uint64_t offset,void *out,size_t n) {
    return offset<=LONG_MAX && qs_in_range(offset,n,length) &&
           !fseek(f,(long)offset,SEEK_SET) && fread(out,1,n,f)==n;
}

/* Resolve a physical file offset through program headers and SELF mappings.
   Compressed or unreadable parameters are left for the normal load path. */
static int qs_sdk_parameters(FILE *f,uint64_t length,uint32_t kind,struct qs_sdk_param *out) {
    struct qs_self_header self;
    struct qs_self_segment segments[64];
    struct qs_elf_header elf;
    struct qs_phdr ph[64];
    uint64_t start=0;
    unsigned mappings=0;
    if (!qs_sdk_read(f,length,0,&self,sizeof self)) return 0;
    if (self.magic!=0x464c457fu) {
        if ((self.magic!=0xeef51454u && self.magic!=0x1d3d154fu) ||
            !self.count || self.count>64 || self.size>length ||
            !qs_sdk_read(f,length,sizeof self,segments,self.count*sizeof *segments)) return 0;
        mappings=self.count;
        start=sizeof self+mappings*sizeof *segments;
    }
    if (!qs_sdk_read(f,length,start,&elf,sizeof elf) ||
        memcmp(elf.ident,"\177ELF\2\1",6) || elf.machine!=62 ||
        elf.phoff<sizeof elf || elf.phsize!=sizeof *ph || !elf.count || elf.count>64 ||
        !qs_in_range(start,elf.phoff,length) ||
        !qs_sdk_read(f,length,start+elf.phoff,ph,elf.count*sizeof *ph)) return 0;
    const struct qs_phdr *parameter=NULL;
    for (unsigned i=0;i<elf.count;i++) if (ph[i].type==kind) {
        if (parameter) return 0;
        parameter=ph+i;
    }
    if (!parameter || parameter->filesz<24) return 0;
    uint64_t offset=parameter->offset;
    if (mappings) {
        unsigned found=0;
        for (unsigned i=0;i<mappings;i++) {
            const struct qs_self_segment *s=segments+i;
            unsigned index=(s->flags>>20)&0xfff;
            if (!(s->flags&0x800) || index>=elf.count) continue;
            const struct qs_phdr *h=ph+index;
            if (h->type!=1 || parameter->va<h->va ||
                !qs_in_range(parameter->va-h->va,24,h->filesz)) continue;
            uint64_t delta=parameter->va-h->va;
            if ((s->flags&2) || s->stored!=s->size || s->size!=h->filesz ||
                !qs_in_range(delta,24,s->stored) || !qs_in_range(s->offset,s->stored,length)) return 0;
            if (found++) return 0;
            offset=s->offset+delta;
        }
        if (!found) return 0;
    }
    struct { uint64_t size; uint32_t magic,version; struct qs_sdk_pair words; } data;
    uint32_t magic=kind==0x61000001u ? 0x4942524fu : 0x3c13f4bfu;
    if (!qs_sdk_read(f,length,offset,&data,sizeof data) || data.magic!=magic ||
        data.size!=parameter->filesz || !data.words.abi || !data.words.sdk) return 0;
    *out=(struct qs_sdk_param){offset+16,data.words};
    return 1;
}

static int qs_sdk_file(const char *path,uint32_t kind,struct qs_sdk_param *out) {
    FILE *f=fopen(path,"rb");
    if (!f) return 0;
    long length=fseek(f,0,SEEK_END) ? -1 : ftell(f);
    int ok=length>=0 && qs_sdk_parameters(f,(uint64_t)length,kind,out);
    fclose(f);
    return ok;
}

static int qs_sdk_same(struct qs_sdk_pair a,struct qs_sdk_pair b) {
    return a.abi==b.abi && a.sdk==b.sdk;
}

static int qs_sdk_probe(const char *mount,const char *leaf,uint32_t kind,struct qs_sdk_host *out) {
    char path[256];
    int n=snprintf(path,sizeof path,"%s/%s/app0/%s",QS_SANDBOX_ROOT,mount,leaf);
    struct qs_sdk_param param;
    if (n<0 || (size_t)n>=sizeof path || !qs_sdk_file(path,kind,&param)) return 0;
    out->words=param.words;
    memcpy(out->path,path,(size_t)n+1);
    return 1;
}

/* Prefer process metadata. libc is a reference only when eboot is unreadable.
   Different SDK pairs across mounted copies are ambiguous and are not used. */
static int qs_sdk_host_pair(const char *title,struct qs_sdk_host *out) {
    size_t n=strlen(title);
    if (n!=9 || strncmp(title,"PPSA",4)) return 0;
    for (size_t i=4;i<n;i++) if (title[i]<'0' || title[i]>'9') return 0;
    for (unsigned pass=0;pass<2;pass++) {
        const char *leaf=pass ? "sce_module/libc.prx" : "eboot.bin";
        uint32_t kind=pass ? 0x61000002u : 0x61000001u;
        char primary[32];
        snprintf(primary,sizeof primary,"%s_000",title);
        struct qs_sdk_host candidate;
        int found=qs_sdk_probe(primary,leaf,kind,&candidate);
        if (found) *out=candidate;
        DIR *directory=opendir(QS_SANDBOX_ROOT);
        if (directory) {
            struct dirent *entry;
            while ((entry=readdir(directory))) {
                const char *name=entry->d_name;
                if (strlen(name)!=n+4 || strncmp(name,title,n) || name[n]!='_' ||
                    name[n+1]<'0' || name[n+1]>'9' || name[n+2]<'0' || name[n+2]>'9' ||
                    name[n+3]<'0' || name[n+3]>'9' || !strcmp(name,primary)) continue;
                if (!qs_sdk_probe(name,leaf,kind,&candidate)) continue;
                if (found && !qs_sdk_same(candidate.words,out->words)) {
                    closedir(directory);
                    lg("QSSR: SDK match unavailable, mounted game SDK values disagree");
                    return 0;
                }
                *out=candidate;
                found=1;
            }
            closedir(directory);
        }
        if (found) return 1;
    }
    return 0;
}

static void qs_sdk_digest(const uint8_t *bytes,size_t size,uint8_t out[32]) {
    br_sha256_context ctx;
    br_sha256_init(&ctx);
    br_sha256_update(&ctx,bytes,size);
    br_sha256_out(&ctx,out);
}

static int qs_sdk_check_copy(const char *path,size_t size,const uint8_t digest[32],
                             const struct qs_offsets *expected,struct qs_module_info *out) {
    FILE *f=fopen(path,"rb");
    if (!f) return 0;
    long length=fseek(f,0,SEEK_END) ? -1 : ftell(f);
    struct qs_module_info checked={0};
    int ok=length>=0 && (uint64_t)length==size && qs_file_sha256(f,size,checked.sha256) &&
           !memcmp(checked.sha256,digest,32) && qs_prx_offsets(f,size,&checked.offsets) &&
           !memcmp(&checked.offsets,expected,sizeof *expected);
    fclose(f);
    if (ok) *out=checked;
    return ok;
}

/* The game's loader also needs read/execute access to the generated file.
   fopen creates a data file, so set the executable mode explicitly. */
static int qs_sdk_copy_permissions(const char *path) {
    struct stat directory,file;
    if (stat(QS_SDK_DIR,&directory) || !S_ISDIR(directory.st_mode) ||
        chmod(QS_SDK_DIR,0755) || chmod(path,0755) || stat(path,&file) ||
        !S_ISREG(file.st_mode) || (file.st_mode&0777)!=0755) {
        lg("QSSR: SDK copy permissions could not be set, errno %d",errno);
        return 0;
    }
    lg("QSSR: SDK copy permissions %04o, uid %u, gid %u",
       (unsigned)(file.st_mode&0777),(unsigned)file.st_uid,(unsigned)file.st_gid);
    return 1;
}

/* Returns either the verified original path or a verified generated copy.
   Errors in matching keep the existing loader and TAA fallback available. */
static const char *qs_sdk_select(const char *title,const char *source,struct qs_module_info *file) {
    struct qs_sdk_host host;
    if (!qs_sdk_host_pair(title,&host)) {
        lg("QSSR: SDK match unavailable, cannot read this game's process or libc parameters");
        return source;
    }
    FILE *f=fopen(source,"rb");
    if (!f) { lg("QSSR: SDK match cannot reopen original PRX"); return source; }
    long length=fseek(f,0,SEEK_END) ? -1 : ftell(f);
    struct qs_sdk_param param;
    if (length<=0 || !qs_sdk_parameters(f,(uint64_t)length,0x61000002u,&param)) {
        fclose(f);
        lg("QSSR: SDK match cannot read original PRX module parameters");
        return source;
    }
    lg("QSSR: SDK reference %s = %08x/%08x; original PRX = %08x/%08x",
       host.path,host.words.abi,host.words.sdk,param.words.abi,param.words.sdk);
    if (qs_sdk_same(param.words,host.words)) {
        fclose(f);
        lg("QSSR: SDK metadata already matches, using original PRX");
        return source;
    }
    size_t size=(size_t)length;
    uint8_t *bytes=malloc(size);
    int read_ok=bytes && !fseek(f,0,SEEK_SET) && fread(bytes,1,size,f)==size && !ferror(f);
    fclose(f);
    if (!read_ok) { free(bytes); lg("QSSR: SDK match could not read original PRX"); return source; }
    uint8_t digest[32];
    qs_sdk_digest(bytes,size,digest);
    if (memcmp(digest,file->sha256,32)) {
        free(bytes);
        lg("QSSR: SDK match original PRX changed after verification, skipped");
        return NULL;
    }
    memcpy(bytes+param.offset,&host.words,sizeof host.words);
    qs_sdk_digest(bytes,size,digest);
    struct qs_module_info checked;
    if (qs_sdk_check_copy(QS_SDK_MODULE_PATH,size,digest,&file->offsets,&checked)) {
        free(bytes);
        if (!qs_sdk_copy_permissions(QS_SDK_MODULE_PATH)) return source;
        *file=checked;
        lg("QSSR: SDK match verified cached copy, original preserved");
        return QS_SDK_MODULE_PATH;
    }
    if (mkdir(QS_SDK_DIR,0777) && errno!=EEXIST) {
        free(bytes);
        lg("QSSR: SDK match cannot create cache directory, using original PRX");
        return source;
    }
    const char *temporary=QS_SDK_MODULE_PATH ".tmp";
    f=fopen(temporary,"wb");
    int written=0;
    if (f) {
        written=fwrite(bytes,1,size,f)==size;
        if (fclose(f)) written=0;
    }
    free(bytes);
    if (!written || !qs_sdk_check_copy(temporary,size,digest,&file->offsets,&checked) ||
        !qs_sdk_copy_permissions(temporary) ||
        rename(temporary,QS_SDK_MODULE_PATH)) {
        unlink(temporary);
        lg("QSSR: SDK match copy failed validation or write, using original PRX");
        return source;
    }
    *file=checked;
    lg("QSSR: SDK match created validated copy at %s, original preserved",QS_SDK_MODULE_PATH);
    return QS_SDK_MODULE_PATH;
}
