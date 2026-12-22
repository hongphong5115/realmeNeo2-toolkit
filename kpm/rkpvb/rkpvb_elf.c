/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * rkpvb_elf.c - In-kernel ELF64 resolver for i2d_ASN1_OCTET_STRING.
 * Walks a target app's mm->mmap to locate conscrypt's libcrypto.so (or
 * libjavacrypto.so fallback), parses PT_LOAD + PT_DYNAMIC via access_process_vm,
 * and returns the exact user VA without any userspace helper binary.
 */
#include "rkpvb_core.h"

#define ELF_MAGIC0 0x7f
#define ELF_MAGIC1 'E'
#define ELF_MAGIC2 'L'
#define ELF_MAGIC3 'F'
#define ELFCLASS64 2

#define PT_LOAD    1U
#define PT_DYNAMIC 2U

#define DT_NULL     0
#define DT_HASH     4
#define DT_STRTAB   5
#define DT_SYMTAB   6
#define DT_STRSZ    10
#define DT_SYMENT   11
#define DT_GNU_HASH 0x6ffffef5ULL

struct rkp_elf64_ehdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};

struct rkp_elf64_phdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
};

struct rkp_elf64_dyn {
    int64_t  d_tag;
    uint64_t d_val;
};

struct rkp_elf64_sym {
    uint32_t st_name;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
};

struct lib_cand {
    unsigned long base;
    unsigned long exec_start;
    unsigned long exec_end;
    uint64_t ino;
    int score; /* 3 = conscrypt/libcrypto.so, 2 = conscrypt/libjavacrypto.so, 1 = other libcrypto.so */
};

static rkp_lock_t g_elf_lock = { 0 };
static unsigned long g_cached_base = 0;
static uint64_t g_cached_ino = 0;
static unsigned long g_cached_va = 0;

void rkpvb_elf_reset_cache(void)
{
    uint64_t fl = rkp_lock_irqsave(&g_elf_lock);
    g_cached_base = 0;
    g_cached_ino = 0;
    g_cached_va = 0;
    rkp_unlock_irqrestore(&g_elf_lock, fl);
}

static int dentry_is_match(void *dentry, int *out_score)
{
    const char *name;
    uint32_t len;
    int is_crypto = 0, is_javacrypto = 0, has_conscrypt = 0;
    void *cur;
    int depth;

    if (!rkp_kptr_valid(dentry))
        return 0;

    name = (const char *)rd_ptr(dentry, OFF_DENTRY_D_NAME_NAME);
    len  = rd_u32(dentry, OFF_DENTRY_D_NAME_LEN);
    if (!rkp_kptr_valid(name))
        return 0;

    if (len == 12 && memcmp(name, "libcrypto.so", 12) == 0)
        is_crypto = 1;
    else if (len == 16 && memcmp(name, "libjavacrypto.so", 16) == 0)
        is_javacrypto = 1;
    else
        return 0;

    cur = rd_ptr(dentry, OFF_DENTRY_D_PARENT);
    for (depth = 0; depth < 8 && rkp_kptr_valid(cur); depth++) {
        void *parent = rd_ptr(cur, OFF_DENTRY_D_PARENT);
        const char *pn = (const char *)rd_ptr(cur, OFF_DENTRY_D_NAME_NAME);
        uint32_t plen  = rd_u32(cur, OFF_DENTRY_D_NAME_LEN);
        if (rkp_kptr_valid(pn) && plen >= 9 && plen < 64) {
            uint32_t i;
            for (i = 0; i + 9 <= plen; i++) {
                if (memcmp(pn + i, "conscrypt", 9) == 0) {
                    has_conscrypt = 1;
                    break;
                }
            }
        }
        if (has_conscrypt || !rkp_kptr_valid(parent) || parent == cur)
            break;
        cur = parent;
    }

    if (is_crypto && has_conscrypt)      *out_score = 3;
    else if (is_javacrypto && has_conscrypt) *out_score = 2;
    else if (is_crypto)                  *out_score = 1;
    else                                 return 0;
    return 1;
}

static int read_proc_mem(void *task, unsigned long addr, void *buf, int len)
{
    if (!g_access_process_vm || !addr || len <= 0)
        return 0;
    return g_access_process_vm(task, addr, buf, len, 0) == len;
}

static uint32_t gnu_hash_str(const char *s)
{
    uint32_t h = 5381U;
    while (*s) {
        h = (h << 5) + h + (uint8_t)*s;
        s++;
    }
    return h;
}

static uint32_t sysv_hash_str(const char *s)
{
    uint32_t h = 0, g;
    while (*s) {
        h = (h << 4) + (uint8_t)*s++;
        g = h & 0xf0000000U;
        if (g)
            h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

static int sym_matches(void *task, unsigned long strtab, uint64_t strsz,
                       const struct rkp_elf64_sym *sym, const char *target, size_t tlen)
{
    char nbuf[40];

    if (sym->st_value == 0 || sym->st_shndx == 0)
        return 0;
    if (strsz && (uint64_t)sym->st_name + tlen + 1 > strsz)
        return 0;
    if (!read_proc_mem(task, strtab + sym->st_name, nbuf, (int)(tlen + 1)))
        return 0;
    return memcmp(nbuf, target, tlen + 1) == 0;
}

static unsigned long lookup_sym_in_elf(void *task, unsigned long base,
                                       unsigned long exec_start, unsigned long exec_end,
                                       const char *target)
{
    struct rkp_elf64_ehdr eh;
    struct rkp_elf64_phdr ph;
    uint64_t min_vaddr = ~0ULL;
    uint64_t dyn_vaddr = 0, dyn_memsz = 0;
    unsigned long load_bias;
    uint64_t strtab = 0, symtab = 0, strsz = 0, syment = sizeof(struct rkp_elf64_sym);
    uint64_t sysv_hash = 0, gnu_hash = 0;
    size_t tlen = strlen(target);
    uint32_t i;

    if (!read_proc_mem(task, base, &eh, (int)sizeof(eh)))
        return 0;
    if (eh.e_ident[0] != ELF_MAGIC0 || eh.e_ident[1] != ELF_MAGIC1 ||
        eh.e_ident[2] != ELF_MAGIC2 || eh.e_ident[3] != ELF_MAGIC3 ||
        eh.e_ident[4] != ELFCLASS64)
        return 0;
    if (eh.e_phentsize != sizeof(ph) || eh.e_phnum == 0 || eh.e_phnum > 64)
        return 0;

    for (i = 0; i < eh.e_phnum; i++) {
        if (!read_proc_mem(task, base + eh.e_phoff + (unsigned long)i * sizeof(ph), &ph, (int)sizeof(ph)))
            return 0;
        if (ph.p_type == PT_LOAD && ph.p_vaddr < min_vaddr)
            min_vaddr = ph.p_vaddr;
        else if (ph.p_type == PT_DYNAMIC) {
            dyn_vaddr = ph.p_vaddr;
            dyn_memsz = ph.p_memsz;
        }
    }
    if (min_vaddr == ~0ULL || dyn_vaddr == 0)
        return 0;

    load_bias = base - (unsigned long)(min_vaddr & ~0xfffULL);
    {
        unsigned long dyn_va = load_bias + (unsigned long)dyn_vaddr;
        uint32_t max_dyn = (uint32_t)(dyn_memsz / sizeof(struct rkp_elf64_dyn));
        if (max_dyn > 128)
            max_dyn = 128;
        for (i = 0; i < max_dyn; i++) {
            struct rkp_elf64_dyn d;
            if (!read_proc_mem(task, dyn_va + (unsigned long)i * sizeof(d), &d, (int)sizeof(d)))
                break;
            if (d.d_tag == DT_NULL)
                break;
            switch ((uint64_t)d.d_tag) {
            case DT_STRTAB:   strtab = d.d_val; break;
            case DT_SYMTAB:   symtab = d.d_val; break;
            case DT_STRSZ:    strsz  = d.d_val; break;
            case DT_SYMENT:   syment = d.d_val; break;
            case DT_HASH:     sysv_hash = d.d_val; break;
            case DT_GNU_HASH: gnu_hash  = d.d_val; break;
            }
        }
    }

    if (!strtab || !symtab || syment != sizeof(struct rkp_elf64_sym))
        return 0;

    /* Android bionic linker relocates DT_* addresses or keeps them relative */
    if (strtab < base) strtab += load_bias;
    if (symtab < base) symtab += load_bias;
    if (sysv_hash && sysv_hash < base) sysv_hash += load_bias;
    if (gnu_hash  && gnu_hash  < base) gnu_hash  += load_bias;

    /* Fast path 1: DT_GNU_HASH (O(1) bucket lookup) */
    if (gnu_hash) {
        uint32_t hdr[4]; /* nbuckets, symoffset, bloom_size, bloom_shift */
        if (read_proc_mem(task, (unsigned long)gnu_hash, hdr, (int)sizeof(hdr)) &&
            hdr[0] > 0 && hdr[0] < 65536 && hdr[2] < 65536) {
            uint32_t h = gnu_hash_str(target);
            unsigned long buckets_va = (unsigned long)gnu_hash + 16UL + (unsigned long)hdr[2] * 8UL;
            unsigned long chains_va  = buckets_va + (unsigned long)hdr[0] * 4UL;
            uint32_t idx = 0;
            if (read_proc_mem(task, buckets_va + (unsigned long)(h % hdr[0]) * 4UL, &idx, 4) &&
                idx >= hdr[1]) {
                uint32_t guard;
                for (guard = 0; guard < 256; guard++, idx++) {
                    uint32_t ch = 0;
                    struct rkp_elf64_sym sym;
                    if (!read_proc_mem(task, chains_va + (unsigned long)(idx - hdr[1]) * 4UL, &ch, 4))
                        break;
                    if (((ch ^ h) & ~1U) == 0) {
                        if (read_proc_mem(task, (unsigned long)symtab + (unsigned long)idx * sizeof(sym),
                                          &sym, (int)sizeof(sym)) &&
                            sym_matches(task, (unsigned long)strtab, strsz, &sym, target, tlen)) {
                            unsigned long va = load_bias + (unsigned long)sym.st_value;
                            if (va >= exec_start && va < exec_end)
                                return va;
                        }
                    }
                    if (ch & 1U)
                        break;
                }
            }
        }
    }

    /* Fast path 2: DT_HASH (SysV hash table) */
    if (sysv_hash) {
        uint32_t hdr[2]; /* nbucket, nchain */
        if (read_proc_mem(task, (unsigned long)sysv_hash, hdr, (int)sizeof(hdr)) &&
            hdr[0] > 0 && hdr[0] < 65536 && hdr[1] > 0 && hdr[1] < 131072) {
            uint32_t h = sysv_hash_str(target);
            unsigned long buckets_va = (unsigned long)sysv_hash + 8UL;
            unsigned long chains_va  = buckets_va + (unsigned long)hdr[0] * 4UL;
            uint32_t idx = 0, guard;
            if (read_proc_mem(task, buckets_va + (unsigned long)(h % hdr[0]) * 4UL, &idx, 4)) {
                for (guard = 0; idx != 0 && idx < hdr[1] && guard < 256; guard++) {
                    struct rkp_elf64_sym sym;
                    if (read_proc_mem(task, (unsigned long)symtab + (unsigned long)idx * sizeof(sym),
                                      &sym, (int)sizeof(sym)) &&
                        sym_matches(task, (unsigned long)strtab, strsz, &sym, target, tlen)) {
                        unsigned long va = load_bias + (unsigned long)sym.st_value;
                        if (va >= exec_start && va < exec_end)
                            return va;
                    }
                    if (!read_proc_mem(task, chains_va + (unsigned long)idx * 4UL, &idx, 4))
                        break;
                }
            }
        }
    }

    return 0;
}

unsigned long rkpvb_resolve_bp_addr(void *task, void *mm)
{
    struct lib_cand cands[4];
    int nc = 0, i, j;
    void *sem, *vma;
    unsigned long found_va = 0;

    if (!rkp_kptr_valid(task) || !rkp_kptr_valid(mm) ||
        (!g_down_read && !g_down_read_trylock) || !g_up_read || !g_access_process_vm)
        return 0;

    memset(cands, 0, sizeof(cands));

    /* Snapshot matching VMAs under mmap_sem, then drop mmap_sem BEFORE access_process_vm */
    sem = (uint8_t *)mm + OFF_MM_MMAP_SEM;
    if (g_down_read) {
        g_down_read(sem);
    } else if (!g_down_read_trylock(sem)) {
        return 0;
    }

    vma = rd_ptr(mm, OFF_MM_MMAP);
    while (rkp_kptr_valid(vma)) {
        void *vm_file = rd_ptr(vma, OFF_VMA_VM_FILE);
        if (rkp_kptr_valid(vm_file)) {
            void *dentry = rd_ptr(vm_file, OFF_FILE_F_PATH_DENTRY);
            void *inode  = rd_ptr(vm_file, OFF_FILE_F_INODE);
            int score = 0;
            if (rkp_kptr_valid(inode) && dentry_is_match(dentry, &score)) {
                uint64_t ino   = rd_u64(inode, OFF_INODE_I_INO);
                uint64_t pgoff = rd_u64(vma, OFF_VMA_VM_PGOFF);
                uint64_t flags = rd_u64(vma, OFF_VMA_VM_FLAGS);
                unsigned long vs = (unsigned long)rd_u64(vma, OFF_VMA_VM_START);
                unsigned long ve = (unsigned long)rd_u64(vma, OFF_VMA_VM_END);

                int slot = -1;
                for (i = 0; i < nc; i++) {
                    if (cands[i].ino == ino) {
                        slot = i;
                        break;
                    }
                }
                if (slot < 0 && nc < 4) {
                    slot = nc++;
                    cands[slot].ino = ino;
                    cands[slot].score = score;
                }
                if (slot >= 0) {
                    if (pgoff == 0 && (cands[slot].base == 0 || vs < cands[slot].base))
                        cands[slot].base = vs;
                    if (flags & RKPVB_VM_EXEC) {
                        if (cands[slot].exec_start == 0 || vs < cands[slot].exec_start)
                            cands[slot].exec_start = vs;
                        if (ve > cands[slot].exec_end)
                            cands[slot].exec_end = ve;
                    }
                }
            }
        }
        vma = rd_ptr(vma, OFF_VMA_VM_NEXT);
    }

    g_up_read(sem);

    /* Sort candidates descending by score (3 = conscrypt/libcrypto.so first) */
    for (i = 0; i < nc; i++) {
        for (j = i + 1; j < nc; j++) {
            if (cands[j].score > cands[i].score) {
                struct lib_cand tmp = cands[i];
                cands[i] = cands[j];
                cands[j] = tmp;
            }
        }
    }

    /* Check cache first */
    for (i = 0; i < nc; i++) {
        uint64_t fl;
        if (!cands[i].base || !cands[i].exec_end)
            continue;
        fl = rkp_lock_irqsave(&g_elf_lock);
        if (g_cached_va && g_cached_base == cands[i].base && g_cached_ino == cands[i].ino) {
            found_va = g_cached_va;
            rkp_unlock_irqrestore(&g_elf_lock, fl);
            return found_va;
        }
        rkp_unlock_irqrestore(&g_elf_lock, fl);
    }

    /* Parse ELF64 from target process memory */
    for (i = 0; i < nc; i++) {
        if (!cands[i].base || !cands[i].exec_end)
            continue;
        found_va = lookup_sym_in_elf(task, cands[i].base, cands[i].exec_start,
                                     cands[i].exec_end, "i2d_ASN1_OCTET_STRING");
        if (found_va) {
            uint64_t fl = rkp_lock_irqsave(&g_elf_lock);
            g_cached_base = cands[i].base;
            g_cached_ino  = cands[i].ino;
            g_cached_va   = found_va;
            rkp_unlock_irqrestore(&g_elf_lock, fl);
            RKPVB_DLOG("resolved i2d_ASN1_OCTET_STRING=%lx (base=%lx score=%d)\n",
                       found_va, cands[i].base, cands[i].score);
            return found_va;
        }
    }

    return 0;
}
