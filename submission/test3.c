// test3: remap virtual address B to point to A's physical page

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <string.h>

#define SYS_readMMU  181
#define SYS_writeMMU 182
#define FILE_SIZE (4*1024)

// wrapper for readMMU syscall
long readMMU(unsigned long vaddr, unsigned long *pml4e, unsigned long *pdpte,
             unsigned long *pde, unsigned long *pte) {
    return syscall(SYS_readMMU, vaddr, pml4e, pdpte, pde, pte);
}

// wrapper for writeMMU syscall
long writeMMU(unsigned long vaddr, unsigned long pml4e, unsigned long pdpte,
              unsigned long pde, unsigned long pte) {
    return syscall(SYS_writeMMU, vaddr, pml4e, pdpte, pde, pte);
}

// create file filled with given byte pattern
int make_file(const char *name, unsigned char pattern) {
    FILE *f = fopen(name, "wb");
    if(!f) return -1;
    unsigned char buf[FILE_SIZE];
    memset(buf, pattern, FILE_SIZE);
    fwrite(buf, 1, FILE_SIZE, f);
    fclose(f);
    return 0;
}

int main() {
    int fd_a, fd_b;
    void *addr_a, *addr_b;
    unsigned long pml4e, pdpte, pde, pte_a, pte_b, pte_b_orig;
    unsigned char *p_a, *p_b;

    // create two test files with different patterns
    make_file("fileA.dat", 0xAA);
    make_file("fileB.dat", 0xBB);

    // open both files
    fd_a = open("fileA.dat", O_RDWR);
    fd_b = open("fileB.dat", O_RDWR);

    // map both files into memory
    addr_a = mmap(NULL, FILE_SIZE, PROT_READ|PROT_WRITE,
                  MAP_SHARED, fd_a, 0);
    addr_b = mmap(NULL, FILE_SIZE, PROT_READ|PROT_WRITE,
                  MAP_SHARED, fd_b, 0);

    p_a = (unsigned char*)addr_a;
    p_b = (unsigned char*)addr_b;

    printf("A at 0x%lx, B at 0x%lx\n",
           (unsigned long)addr_a, (unsigned long)addr_b);

    // trigger page faults by reading
    printf("before: A[0]=0x%02x, B[0]=0x%02x\n", p_a[0], p_b[0]);

    // get PTEs for both addresses
    readMMU((unsigned long)addr_a, &pml4e, &pdpte, &pde, &pte_a);
    readMMU((unsigned long)addr_b, &pml4e, &pdpte, &pde, &pte_b_orig);

    // extract physical addresses from PTEs
    printf("A phys=0x%lx, B phys=0x%lx\n",
           (pte_a>>12)<<12, (pte_b_orig>>12)<<12);

    // remap B to A's physical page - keep permission bits from B
    unsigned long new_pte = (pte_a & ~0xFFF) | (pte_b_orig & 0xFFF);
    writeMMU((unsigned long)addr_b, 0, 0, 0, new_pte);

    // verify B now points to A's physical page
    readMMU((unsigned long)addr_b, &pml4e, &pdpte, &pde, &pte_b);
    printf("after remap: B phys=0x%lx\n", (pte_b>>12)<<12);

    // test that A and B now share same physical page
    p_a[0] = 0x42;
    printf("wrote 0x42 to A[0], B[0]=0x%02x\n", p_b[0]);

    // restore B's original PTE to avoid kernel issues
    writeMMU((unsigned long)addr_b, 0, 0, 0, pte_b_orig);

    munmap(addr_a, FILE_SIZE);
    munmap(addr_b, FILE_SIZE);
    close(fd_a);
    close(fd_b);
    return 0;
}
