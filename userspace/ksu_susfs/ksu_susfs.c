/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * ksu_susfs - Static zero-dependency AArch64 CLI for susfs_v240.kpm
 * Speaks exact Simonpunk SuSFS v2.4.0 reboot(0xDEADBEEF, 0xFAFAFAFA, cmd, ptr) ABI.
 * Includes package-to-UID resolution (/data/system/packages.list) and FSUS v1 reader.
 */

typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned long uint64_t;
typedef long int64_t;
typedef unsigned long size_t;
#define NULL ((void *)0)
#include "../../kpm/susfs_v240/susfs_uapi.h"
#include "../../kpm/selinux_hide/selinux_hide_uapi.h"

/* Linux ARM64 syscall numbers */
#define NR_OPENAT     56
#define NR_CLOSE      57
#define NR_READ       63
#define NR_WRITE      64
#define NR_EXIT_GROUP 94
#define NR_REBOOT     142
#define AT_FDCWD      (-100)
#define O_RDONLY      0

static long sc4(long nr, long a0, long a1, long a2, long a3)
{
    register long x8 __asm__("x8") = nr;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    register long x3 __asm__("x3") = a3;
    __asm__ volatile("svc #0"
                     : "+r"(x0)
                     : "r"(x1), "r"(x2), "r"(x3), "r"(x8)
                     : "memory");
    return x0;
}

static size_t slen(const char *s)
{
    size_t n = 0;
    while (s && s[n]) n++;
    return n;
}

static int scmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

static void scpy(char *dst, const char *src, size_t max_len)
{
    size_t i = 0;
    if (!dst || max_len == 0) return;
    while (src && i + 1 < max_len && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void memzero(void *p, size_t n)
{
    uint8_t *b = (uint8_t *)p;
    size_t i;
    for (i = 0; i < n; i++) b[i] = 0;
}

static void wfd(int fd, const char *s)
{
    if (s && *s)
        sc4(NR_WRITE, fd, (long)s, (long)slen(s), 0);
}

static void wout(const char *s) { wfd(1, s); }
static void werr(const char *s) { wfd(2, s); }

static void wdec(int fd, long v)
{
    char buf[32];
    int i = 0, neg = 0;
    unsigned long u;
    if (v < 0) { neg = 1; u = (unsigned long)(-v); }
    else { u = (unsigned long)v; }
    if (u == 0) buf[i++] = '0';
    while (u > 0) { buf[i++] = (char)('0' + (u % 10)); u /= 10; }
    if (neg) buf[i++] = '-';
    while (i > 0) {
        char c = buf[--i];
        sc4(NR_WRITE, fd, (long)&c, 1, 0);
    }
}

static long parse_i64(const char *s)
{
    long v = 0;
    int neg = 0;
    if (!s) return 0;
    if (*s == '-') { neg = 1; s++; }
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        while (*s) {
            char c = *s++;
            if (c >= '0' && c <= '9') v = (v << 4) | (c - '0');
            else if (c >= 'a' && c <= 'f') v = (v << 4) | (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v = (v << 4) | (c - 'A' + 10);
            else break;
        }
        return neg ? -v : v;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    return neg ? -v : v;
}

static long susfs_call(uint32_t cmd, void *arg)
{
    return sc4(NR_REBOOT, (long)KSU_INSTALL_MAGIC1, (long)SUSFS_MAGIC, (long)cmd, (long)arg);
}

static long read_whole_file(const char *path, char *buf, size_t max_len)
{
    long fd = sc4(NR_OPENAT, AT_FDCWD, (long)path, O_RDONLY, 0);
    size_t total = 0;
    if (fd < 0) return fd;
    while (total + 1 < max_len) {
        long n = sc4(NR_READ, fd, (long)(buf + total), (long)(max_len - 1 - total), 0);
        if (n <= 0) break;
        total += (size_t)n;
    }
    sc4(NR_CLOSE, fd, 0, 0, 0);
    buf[total] = '\0';
    return (long)total;
}

/* Static buffers (avoid stack overflow) */
static union {
    struct st_susfs_sus_path sus_path;
    struct st_susfs_sus_path_uid_filter path_uid;
    struct st_susfs_hide_sus_mnts_for_non_su_procs hide_mnts;
    struct st_susfs_sus_kstat kstat;
    struct st_susfs_uname uname;
    struct st_susfs_log log;
    struct st_susfs_spoof_cmdline_or_bootconfig cmdline;
    struct st_susfs_open_redirect redir;
    struct st_susfs_sus_map sus_map;
    struct st_susfs_priority_uid_filter prio_uid;
    struct st_susfs_avc_log_spoofing avc;
    struct st_susfs_enabled_features features;
    struct st_susfs_variant variant;
    struct st_susfs_version version;
    struct st_susfs_kpm_uid_mode uid_mode;
} g_req;

static char g_pkg_file[262144];
static char g_uid_csv[SUSFS_APP_STR_BUF_SIZE];

static int is_digits_only(const char *s, size_t len)
{
    size_t i;
    if (len == 0) return 0;
    for (i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
    }
    return 1;
}

/* Resolve package name via /data/system/packages.list -> numeric UID string */
static int lookup_pkg_uid(const char *pkg, size_t plen, char *uid_out, size_t umax)
{
    const char *p = g_pkg_file;
    while (*p) {
        const char *line = p;
        const char *sp = line;
        while (*sp && *sp != ' ' && *sp != '\t' && *sp != '\n') sp++;
        if ((size_t)(sp - line) == plen) {
            size_t i;
            int eq = 1;
            for (i = 0; i < plen; i++) {
                if (line[i] != pkg[i]) { eq = 0; break; }
            }
            if (eq && (*sp == ' ' || *sp == '\t')) {
                const char *u = sp;
                size_t j = 0;
                while (*u == ' ' || *u == '\t') u++;
                while (*u >= '0' && *u <= '9' && j + 1 < umax)
                    uid_out[j++] = *u++;
                uid_out[j] = '\0';
                return j > 0 ? 1 : 0;
            }
        }
        while (*p && *p != '\n') p++;
        if (*p == '\n') p++;
    }
    return 0;
}

/* Accepts comma/semicolon-separated UIDs or package names, writes numeric UID CSV to g_uid_csv */
static void resolve_pkg_or_uid_list(const char *input)
{
    size_t out_pos = 0;
    const char *p = input;

    g_uid_csv[0] = '\0';
    if (!input || !input[0] || scmp(input, "clear") == 0 || scmp(input, "none") == 0) {
        scpy(g_uid_csv, "clear", sizeof(g_uid_csv));
        return;
    }

    if (read_whole_file("/data/system/packages.list", g_pkg_file, sizeof(g_pkg_file)) < 0)
        g_pkg_file[0] = '\0';

    while (*p) {
        const char *tok;
        size_t tlen;
        char uid_buf[24];
        const char *emit = NULL;

        while (*p == ',' || *p == ';' || *p == ' ' || *p == '\t' || *p == '\n') p++;
        if (!*p) break;
        tok = p;
        while (*p && *p != ',' && *p != ';' && *p != ' ' && *p != '\t' && *p != '\n') p++;
        tlen = (size_t)(p - tok);

        if (is_digits_only(tok, tlen)) {
            if (tlen < sizeof(uid_buf)) {
                size_t k;
                for (k = 0; k < tlen; k++) uid_buf[k] = tok[k];
                uid_buf[tlen] = '\0';
                emit = uid_buf;
            }
        } else if (lookup_pkg_uid(tok, tlen, uid_buf, sizeof(uid_buf))) {
            emit = uid_buf;
        }

        if (emit) {
            size_t elen = slen(emit);
            if (out_pos + elen + 2 < sizeof(g_uid_csv)) {
                size_t k;
                if (out_pos > 0) g_uid_csv[out_pos++] = ',';
                for (k = 0; k < elen; k++) g_uid_csv[out_pos++] = emit[k];
                g_uid_csv[out_pos] = '\0';
            }
        }
    }

    if (out_pos == 0)
        scpy(g_uid_csv, "clear", sizeof(g_uid_csv));
}

/* Decode SukiSU-Nova binary FSUS v1 file to key=value lines on stdout */
static int dump_fsus_file(const char *path)
{
    long n = read_whole_file(path, g_pkg_file, sizeof(g_pkg_file));
    const uint8_t *b = (const uint8_t *)g_pkg_file;
    uint32_t ver, cnt, pos = 12, i;

    if (n < 12) return 1;
    if (b[0] != 'F' || b[1] != 'S' || b[2] != 'U' || b[3] != 'S') return 2;
    ver = (uint32_t)b[4] | ((uint32_t)b[5] << 8) | ((uint32_t)b[6] << 16) | ((uint32_t)b[7] << 24);
    cnt = (uint32_t)b[8] | ((uint32_t)b[9] << 8) | ((uint32_t)b[10] << 16) | ((uint32_t)b[11] << 24);
    (void)ver;

    for (i = 0; i < cnt && pos + 8 <= (uint32_t)n; i++) {
        uint32_t klen = (uint32_t)b[pos] | ((uint32_t)b[pos+1] << 8) | ((uint32_t)b[pos+2] << 16) | ((uint32_t)b[pos+3] << 24);
        uint32_t vlen;
        pos += 4;
        if (pos + klen + 4 > (uint32_t)n) break;
        sc4(NR_WRITE, 1, (long)(b + pos), (long)klen, 0);
        wout("=");
        pos += klen;
        vlen = (uint32_t)b[pos] | ((uint32_t)b[pos+1] << 8) | ((uint32_t)b[pos+2] << 16) | ((uint32_t)b[pos+3] << 24);
        pos += 4;
        if (pos + vlen > (uint32_t)n) break;
        sc4(NR_WRITE, 1, (long)(b + pos), (long)vlen, 0);
        wout("\n");
        pos += vlen;
    }
    return 0;
}

static void usage(void)
{
    wout("ksu_susfs (SuSFS v2.4.0 KPM CLI)\n"
         "  show version|variant|enabled_features\n"
         "  add_sus_path <path>\n"
         "  add_sus_path_loop <path>\n"
         "  set_sus_path_uid_filter <pkgs_or_uids|clear>\n"
         "  add_sus_map <path>\n"
         "  add_sus_kstat <path>\n"
         "  update_sus_kstat <path>\n"
         "  update_sus_kstat_full_clone <path>\n"
         "  add_sus_kstat_statically <path> <ino> <dev> <nlink> <size> <at_s> <at_ns> <mt_s> <mt_ns> <ct_s> <ct_ns> <blocks> <blksize>\n"
         "  set_uname <release> <version>\n"
         "  set_cmdline_or_bootconfig <file_path>\n"
         "  add_open_redirect <target> <redirected> <uid_scheme>\n"
         "  hide_sus_mnts_for_non_su_procs <0|1>\n"
         "  enable_avc_log_spoofing <0|1>\n"
         "  enable_log <0|1>\n"
         "  set_priority_uid_filter <pkgs_or_uids|clear>\n"
         "  set_uid_mode <non_su|exclude>\n"
         "  clear_all\n"
         "  dump_fsus <path>\n");
}

int c_main(int argc, const char **argv)
{
    long rc;

    if (argc < 2) {
        usage();
        return 1;
    }

    if (scmp(argv[1], "show") == 0 && argc >= 3) {
        if (scmp(argv[2], "version") == 0) {
            memzero(&g_req.version, sizeof(g_req.version));
            g_req.version.err = 126;
            susfs_call(CMD_SUSFS_SHOW_VERSION, &g_req.version);
            if (g_req.version.err != 0) return g_req.version.err;
            wout(g_req.version.susfs_version);
            wout("\n");
            return 0;
        }
        if (scmp(argv[2], "variant") == 0) {
            memzero(&g_req.variant, sizeof(g_req.variant));
            g_req.variant.err = 126;
            susfs_call(CMD_SUSFS_SHOW_VARIANT, &g_req.variant);
            if (g_req.variant.err != 0) return g_req.variant.err;
            wout(g_req.variant.susfs_variant);
            wout("\n");
            return 0;
        }
        if (scmp(argv[2], "enabled_features") == 0) {
            memzero(&g_req.features, sizeof(g_req.features));
            g_req.features.err = 126;
            susfs_call(CMD_SUSFS_SHOW_ENABLED_FEATURES, &g_req.features);
            if (g_req.features.err != 0) return g_req.features.err;
            wout(g_req.features.enabled_features);
            return 0;
        }
        return 1;
    }

    if (scmp(argv[1], "add_sus_path") == 0 && argc >= 3) {
        memzero(&g_req.sus_path, sizeof(g_req.sus_path));
        scpy(g_req.sus_path.target_pathname, argv[2], sizeof(g_req.sus_path.target_pathname));
        g_req.sus_path.err = 126;
        susfs_call(CMD_SUSFS_ADD_SUS_PATH, &g_req.sus_path);
        return g_req.sus_path.err;
    }

    if (scmp(argv[1], "add_sus_path_loop") == 0 && argc >= 3) {
        memzero(&g_req.sus_path, sizeof(g_req.sus_path));
        scpy(g_req.sus_path.target_pathname, argv[2], sizeof(g_req.sus_path.target_pathname));
        g_req.sus_path.err = 126;
        susfs_call(CMD_SUSFS_ADD_SUS_PATH_LOOP, &g_req.sus_path);
        return g_req.sus_path.err;
    }

    if (scmp(argv[1], "set_sus_path_uid_filter") == 0) {
        memzero(&g_req.path_uid, sizeof(g_req.path_uid));
        resolve_pkg_or_uid_list(argc >= 3 ? argv[2] : "clear");
        scpy(g_req.path_uid.app_strings, g_uid_csv, sizeof(g_req.path_uid.app_strings));
        g_req.path_uid.err = 126;
        susfs_call(CMD_SUSFS_SET_SUS_PATH_UID_FILTER, &g_req.path_uid);
        return g_req.path_uid.err;
    }

    if (scmp(argv[1], "add_sus_map") == 0 && argc >= 3) {
        memzero(&g_req.sus_map, sizeof(g_req.sus_map));
        scpy(g_req.sus_map.target_pathname, argv[2], sizeof(g_req.sus_map.target_pathname));
        g_req.sus_map.err = 126;
        susfs_call(CMD_SUSFS_ADD_SUS_MAP, &g_req.sus_map);
        return g_req.sus_map.err;
    }

    if (scmp(argv[1], "add_sus_kstat") == 0 && argc >= 3) {
        memzero(&g_req.kstat, sizeof(g_req.kstat));
        scpy(g_req.kstat.target_pathname, argv[2], sizeof(g_req.kstat.target_pathname));
        g_req.kstat.flags = 0x0FF3;
        g_req.kstat.err = 126;
        susfs_call(CMD_SUSFS_ADD_SUS_KSTAT, &g_req.kstat);
        return g_req.kstat.err;
    }

    if ((scmp(argv[1], "update_sus_kstat") == 0 || scmp(argv[1], "update_sus_kstat_full_clone") == 0) && argc >= 3) {
        memzero(&g_req.kstat, sizeof(g_req.kstat));
        scpy(g_req.kstat.target_pathname, argv[2], sizeof(g_req.kstat.target_pathname));
        g_req.kstat.flags = (scmp(argv[1], "update_sus_kstat_full_clone") == 0)
            ? 0x0FFF
            : (0x0FFF & ~(KSTAT_SPOOF_SIZE | KSTAT_SPOOF_BLOCKS));
        g_req.kstat.err = 126;
        susfs_call(CMD_SUSFS_UPDATE_SUS_KSTAT, &g_req.kstat);
        return g_req.kstat.err;
    }

    if (scmp(argv[1], "add_sus_kstat_statically") == 0 && argc >= 15) {
        int flags = 0;
        memzero(&g_req.kstat, sizeof(g_req.kstat));
        g_req.kstat.is_statically = 1;
        scpy(g_req.kstat.target_pathname, argv[2], sizeof(g_req.kstat.target_pathname));
        if (scmp(argv[3], "default") != 0)  { g_req.kstat.spoofed_ino = (unsigned long)parse_i64(argv[3]); flags |= KSTAT_SPOOF_INO; }
        if (scmp(argv[4], "default") != 0)  { g_req.kstat.spoofed_dev = (unsigned long)parse_i64(argv[4]); flags |= KSTAT_SPOOF_DEV; }
        if (scmp(argv[5], "default") != 0)  { g_req.kstat.spoofed_nlink = (unsigned int)parse_i64(argv[5]); flags |= KSTAT_SPOOF_NLINK; }
        if (scmp(argv[6], "default") != 0)  { g_req.kstat.spoofed_size = (long long)parse_i64(argv[6]); flags |= KSTAT_SPOOF_SIZE; }
        if (scmp(argv[7], "default") != 0)  { g_req.kstat.spoofed_atime_tv_sec = (long)parse_i64(argv[7]); flags |= KSTAT_SPOOF_ATIME_TV_SEC; }
        if (scmp(argv[8], "default") != 0)  { g_req.kstat.spoofed_atime_tv_nsec = (unsigned long)parse_i64(argv[8]); flags |= KSTAT_SPOOF_ATIME_TV_NSEC; }
        if (scmp(argv[9], "default") != 0)  { g_req.kstat.spoofed_mtime_tv_sec = (long)parse_i64(argv[9]); flags |= KSTAT_SPOOF_MTIME_TV_SEC; }
        if (scmp(argv[10], "default") != 0) { g_req.kstat.spoofed_mtime_tv_nsec = (unsigned long)parse_i64(argv[10]); flags |= KSTAT_SPOOF_MTIME_TV_NSEC; }
        if (scmp(argv[11], "default") != 0) { g_req.kstat.spoofed_ctime_tv_sec = (long)parse_i64(argv[11]); flags |= KSTAT_SPOOF_CTIME_TV_SEC; }
        if (scmp(argv[12], "default") != 0) { g_req.kstat.spoofed_ctime_tv_nsec = (unsigned long)parse_i64(argv[12]); flags |= KSTAT_SPOOF_CTIME_TV_NSEC; }
        if (scmp(argv[13], "default") != 0) { g_req.kstat.spoofed_blocks = (long long)parse_i64(argv[13]); flags |= KSTAT_SPOOF_BLOCKS; }
        if (scmp(argv[14], "default") != 0) { g_req.kstat.spoofed_blksize = (unsigned long)parse_i64(argv[14]); flags |= KSTAT_SPOOF_BLKSIZE; }
        g_req.kstat.flags = flags;
        g_req.kstat.err = 126;
        susfs_call(CMD_SUSFS_ADD_SUS_KSTAT_STATICALLY, &g_req.kstat);
        return g_req.kstat.err;
    }

    if (scmp(argv[1], "set_uname") == 0 && argc >= 4) {
        memzero(&g_req.uname, sizeof(g_req.uname));
        scpy(g_req.uname.release, argv[2], sizeof(g_req.uname.release));
        scpy(g_req.uname.version, argv[3], sizeof(g_req.uname.version));
        g_req.uname.err = 126;
        susfs_call(CMD_SUSFS_SET_UNAME, &g_req.uname);
        return g_req.uname.err;
    }

    if (scmp(argv[1], "set_cmdline_or_bootconfig") == 0 && argc >= 3) {
        memzero(&g_req.cmdline, sizeof(g_req.cmdline));
        if (read_whole_file(argv[2], g_req.cmdline.fake_cmdline_or_bootconfig,
                            sizeof(g_req.cmdline.fake_cmdline_or_bootconfig)) < 0) {
            werr("failed to read cmdline file\n");
            return 2;
        }
        g_req.cmdline.err = 126;
        susfs_call(CMD_SUSFS_SET_CMDLINE_OR_BOOTCONFIG, &g_req.cmdline);
        return g_req.cmdline.err;
    }

    if (scmp(argv[1], "add_open_redirect") == 0 && argc >= 5) {
        memzero(&g_req.redir, sizeof(g_req.redir));
        scpy(g_req.redir.target_pathname, argv[2], sizeof(g_req.redir.target_pathname));
        scpy(g_req.redir.redirected_pathname, argv[3], sizeof(g_req.redir.redirected_pathname));
        g_req.redir.uid_scheme = (int)parse_i64(argv[4]);
        g_req.redir.err = 126;
        susfs_call(CMD_SUSFS_ADD_OPEN_REDIRECT, &g_req.redir);
        return g_req.redir.err;
    }

    if (scmp(argv[1], "hide_sus_mnts_for_non_su_procs") == 0 && argc >= 3) {
        memzero(&g_req.hide_mnts, sizeof(g_req.hide_mnts));
        g_req.hide_mnts.enabled = (argv[2][0] == '1') ? 1 : 0;
        g_req.hide_mnts.err = 126;
        susfs_call(CMD_SUSFS_HIDE_SUS_MNTS_FOR_NON_SU_PROCS, &g_req.hide_mnts);
        return g_req.hide_mnts.err;
    }

    if (scmp(argv[1], "enable_avc_log_spoofing") == 0 && argc >= 3) {
        memzero(&g_req.avc, sizeof(g_req.avc));
        g_req.avc.enabled = (argv[2][0] == '1') ? 1 : 0;
        g_req.avc.err = 126;
        susfs_call(CMD_SUSFS_ENABLE_AVC_LOG_SPOOFING, &g_req.avc);
        return g_req.avc.err;
    }

    if (scmp(argv[1], "enable_log") == 0 && argc >= 3) {
        memzero(&g_req.log, sizeof(g_req.log));
        g_req.log.enabled = (argv[2][0] == '1') ? 1 : 0;
        g_req.log.err = 126;
        susfs_call(CMD_SUSFS_ENABLE_LOG, &g_req.log);
        return g_req.log.err;
    }

    if (scmp(argv[1], "set_priority_uid_filter") == 0) {
        memzero(&g_req.prio_uid, sizeof(g_req.prio_uid));
        resolve_pkg_or_uid_list(argc >= 3 ? argv[2] : "clear");
        scpy(g_req.prio_uid.app_strings, g_uid_csv, sizeof(g_req.prio_uid.app_strings));
        g_req.prio_uid.err = 126;
        susfs_call(CMD_SUSFS_SET_PRIORITY_UID_FILTER, &g_req.prio_uid);
        return g_req.prio_uid.err;
    }

    if (scmp(argv[1], "set_uid_mode") == 0 && argc >= 3) {
        memzero(&g_req.uid_mode, sizeof(g_req.uid_mode));
        g_req.uid_mode.mode = (scmp(argv[2], "exclude") == 0 || argv[2][0] == '1') ? 1 : 0;
        g_req.uid_mode.err = 126;
        susfs_call(CMD_SUSFS_KPM_SET_UID_MODE, &g_req.uid_mode);
        return g_req.uid_mode.err;
    }

    if (scmp(argv[1], "clear_all") == 0) {
        rc = susfs_call(CMD_SUSFS_KPM_CLEAR_ALL, NULL);
        return (int)rc;
    }

    if (scmp(argv[1], "selinux_hide") == 0 && argc >= 3) {
        if (scmp(argv[2], "add") == 0 && argc >= 4) {
            struct st_sehide_context c;
            memzero(&c, sizeof(c));
            scpy(c.token, argv[3], sizeof(c.token));
            c.err = 126;
            sc4(NR_REBOOT, (long)SEHIDE_MAGIC1, (long)SEHIDE_MAGIC2, (long)CMD_SEHIDE_ADD_CONTEXT, (long)&c);
            return c.err;
        }
        if (scmp(argv[2], "clear") == 0) {
            struct st_sehide_context c;
            memzero(&c, sizeof(c));
            c.err = 126;
            sc4(NR_REBOOT, (long)SEHIDE_MAGIC1, (long)SEHIDE_MAGIC2, (long)CMD_SEHIDE_CLEAR_CONTEXTS, (long)&c);
            return c.err;
        }
        {
            struct st_sehide_status st;
            memzero(&st, sizeof(st));
            st.err = 126;
            if (scmp(argv[2], "status") == 0) {
                sc4(NR_REBOOT, (long)SEHIDE_MAGIC1, (long)SEHIDE_MAGIC2, (long)CMD_SEHIDE_GET_STATUS, (long)&st);
                if (st.err == 0) {
                    wout("enabled=");
                    wdec(1, st.enabled ? 1 : 0);
                    wout(" hooks=");
                    wdec(1, (long)st.hooks_active);
                    wout(" blocked=");
                    wdec(1, (long)st.blocked_count);
                    wout("\n");
                }
                return st.err;
            }
            st.enabled = (argv[2][0] == '1') ? 1 : 0;
            sc4(NR_REBOOT, (long)SEHIDE_MAGIC1, (long)SEHIDE_MAGIC2, (long)CMD_SEHIDE_SET_ENABLED, (long)&st);
            return st.err;
        }
    }

    if (scmp(argv[1], "dump_fsus") == 0 && argc >= 3) {
        return dump_fsus_file(argv[2]);
    }

    werr("unknown command: ");
    werr(argv[1]);
    werr("\n");
    wdec(2, argc);
    werr("\n");
    return 1;
}

void _cstart(uint64_t *sp)
{
    int argc = (int)sp[0];
    const char **argv = (const char **)(sp + 1);
    int rc = c_main(argc, argv);
    sc4(NR_EXIT_GROUP, (long)rc, 0, 0, 0);
}

__asm__(
    ".global _start\n"
    "_start:\n"
    "  mov x0, sp\n"
    "  bl _cstart\n"
);
