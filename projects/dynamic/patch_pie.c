/* patch_pie.c -- clear DF_1_PIE from a copy of an ELF executable. */
#define _GNU_SOURCE
#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef DF_1_PIE
#define DF_1_PIE 0x08000000
#endif

int patch_pie(const char *src, const char *dst)
{
    int in = open(src, O_RDONLY);
    if (in < 0) { perror("open src"); return 1; }

    ElfW(Ehdr) eh;
    if (pread(in, &eh, sizeof eh, 0) != sizeof eh) { perror("read ehdr"); close(in); return 1; }
    if (eh.e_ident[EI_CLASS] != ELFCLASS64) {
        fprintf(stderr, "only ELF64 is supported by this tiny patcher\n");
        close(in); return 1;
    }

    /* Copy the whole file first */
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0755);
    if (out < 0) { perror("open dst"); close(in); return 1; }
    char buf[4096];
    ssize_t n;
    while ((n = read(in, buf, sizeof buf)) > 0)
        if (write(out, buf, (size_t)n) != n) { perror("write"); close(in); close(out); return 1; }
    lseek(in, 0, SEEK_SET);

    /* Walk program headers to find PT_DYNAMIC */
    off_t phoff = (off_t)eh.e_phoff;
    ElfW(Phdr) ph;
    ElfW(Addr) dyn_off = 0, dyn_sz = 0;
    for (int i = 0; i < eh.e_phnum; i++) {
        if (pread(in, &ph, sizeof ph, phoff + (off_t)i * sizeof ph) != sizeof ph) break;
        if (ph.p_type == PT_DYNAMIC) {
            dyn_off = ph.p_offset;
            dyn_sz  = ph.p_filesz;
            break;
        }
    }
    if (!dyn_off) { fprintf(stderr, "no PT_DYNAMIC segment\n"); close(in); close(out); return 1; }

    /* Walk the dynamic array, find DT_FLAGS_1, clear DF_1_PIE */
    for (ElfW(Addr) off = 0; off < dyn_sz; off += sizeof(ElfW(Dyn))) {
        ElfW(Dyn) d;
        if (pread(in, &d, sizeof d, (off_t)(dyn_off + off)) != sizeof d) break;
        if (d.d_tag == DT_NULL) break;
        if (d.d_tag == DT_FLAGS_1 && (d.d_un.d_val & DF_1_PIE)) {
            d.d_un.d_val &= ~DF_1_PIE;
            if (pwrite(out, &d, sizeof d, (off_t)(dyn_off + off)) != sizeof d) {
                perror("pwrite"); close(in); close(out); return 1;
            }
            printf("Cleared DF_1_PIE in %s -> %s\n", src, dst);
            close(in); close(out);
            return 0;
        }
    }

    fprintf(stderr, "DF_1_PIE not set or DT_FLAGS_1 not found; nothing to patch\n");
    close(in); close(out);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <input-exe> <output-patched-exe>\n", argv[0]);
        return 1;
    }
    return patch_pie(argv[1], argv[2]);
}