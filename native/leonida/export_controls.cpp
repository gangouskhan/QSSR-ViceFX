#define G6_REDUCED 1
#define G6_FSR4_F4 1
#include "../m3b3/menu_draw.h"
#include "../m3b3/native_ui_controls.h"
#include <string>
static std::string quote(const char *p) {
    std::string s="\"";
    for(;*p;p++) {
        unsigned char c=*p;
        if(c=='"'||c=='\\') { s+='\\';s+=c; }
        else if(c=='\n') s+="\\n";
        else if(c>=32) s+=c;
    }
    return s+'"';
}
int main() {
    vfx_ui_all all;
    printf("[\n");
    for(int i=0;i<all.count;i++) {
        auto &c=all.rows[i];
        std::string help=c.help;
        if(c.kind==VX_ITEM) {
            help+=" Values: ";
            for(int j=0;j<=c.max;j++)
                if(const char *name=vfx_item_value_name(c.id,(uint32_t)j))
                    help+=std::to_string(j)+" "+name+"; ";
        }
        printf("{\"kind\":%d,\"id\":%d,\"page\":%d,\"row\":%d,\"max\":%d,\"tab\":%d,\"section\":%s,\"label\":%s,\"help\":%s}%s\n",
            c.kind,c.id,c.page,c.row,c.max,c.tab,quote(c.section).c_str(),quote(c.label).c_str(),quote(help.c_str()).c_str(),i+1==all.count?"":",");
    }
    printf("]\n");
}
