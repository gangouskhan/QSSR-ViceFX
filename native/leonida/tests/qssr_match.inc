/* Pure compatibility checks from Clippy95/VI.QSSR src/menu.h. Unmodified function bodies. */
static int le_length(const struct le_menu *,const uint64_t *);
static const struct le_menu *le_find(uint64_t count,const struct entry *labels,const uint64_t *rows) {
    for (size_t m=0;m<COUNT(le_menus);m++) {
        const struct le_menu *le=&le_menus[m];
        unsigned i=0;
        if (le->key_count!=count) continue;
        while (i<count && labels[i].key==le->keys[i]) i++;
        if (i==count && le_length(le,rows)>=0) return le;
    }
    return NULL;
}
static int le_length(const struct le_menu *le,const uint64_t *rows) {
    for (unsigned mask=0;mask<4;mask++) {
        unsigned n=0;
        for (unsigned i=0;i<le->row_count;i++) {
            if ((mask&1) && (i==le->hide[0] || i==le->hide[1])) continue;
            if ((mask&2) && i==le->hide[2]) continue;
            if (rows[n]!=g_base+le->rows[i]) break;
            n++;
        }
        if (n==le->row_count-((mask&1)?2u:0u)-(mask>>1) && rows[n]==0) return (int)n;
    }
    return -1;
}
