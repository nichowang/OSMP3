// test2: mmap and demand paging with 16KB file

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string.h>

#define SYS_readMMU  181
#define PTE_PRESENT  (1UL << 0)
#define PTE_RW       (1UL << 1)
#define PTE_USER     (1UL << 2)
#define PTE_ACCESSED (1UL << 5)
#define PTE_DIRTY    (1UL << 6)
#define FILE_SIZE (16 * 1024)

// wrapper for readMMU syscall
long readMMU(unsigned long vaddr, unsigned long *pml4e, unsigned long *pdpte,
             unsigned long *pde, unsigned long *pte) {
    return syscall(SYS_readMMU, vaddr, pml4e, pdpte, pde, pte);
}

// create test file with pattern
int make_file(const char *name, size_t sz) {
    FILE *f = fopen(name, "wb");
    if(!f) return -1;

    // fill file with repeating byte pattern
    for(size_t i=0; i<sz; i++) {
        unsigned char b = i % 256;
        fwrite(&b, 1, 1, f);
    }
    fclose(f);
    return 0;
}

// print PTE info
void print_pte(const char *label, unsigned long pte) {
    printf("%s: 0x%lx ", label, pte);
    if(pte==0) {
        printf("(not present)\n");
        return;
    }
    // print permission bits
    printf("P=%d RW=%d U=%d A=%d D=%d phys=0x%lx\n",
           (pte & PTE_PRESENT)?1:0, (pte & PTE_RW)?1:0,
           (pte & PTE_USER)?1:0, (pte & PTE_ACCESSED)?1:0,
           (pte & PTE_DIRTY)?1:0, (pte >> 12) << 12);
}

int main() {
    int fd;
    void *addr;
    unsigned long pml4e, pdpte, pde, pte1, pte2;
    unsigned int val;

    // create 16KB test file
    if(make_file("testfile.dat", FILE_SIZE) != 0) {
        fprintf(stderr, "cant make file\n");
        return 1;
    }

    // open file for read/write
    fd = open("testfile.dat", O_RDWR);
    if(fd < 0) {
        perror("open");
        return 1;
    }

    // map file into memory
    addr = mmap(NULL, FILE_SIZE, PROT_READ|PROT_WRITE, MAP_SHARED, fd, 0);
    if(addr == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    printf("mapped at 0x%lx\n", (unsigned long)addr);

    // read PTE before accessing memory
    readMMU((unsigned long)addr, &pml4e, &pdpte, &pde, &pte1);
    print_pte("before access", pte1);

    // access the memory to trigger page fault
    memcpy(&val, addr, 4);
    printf("read value: 0x%08x\n", val);

    // read PTE after accessing memory
    readMMU((unsigned long)addr, &pml4e, &pdpte, &pde, &pte2);
    print_pte("after access", pte2);

    // cleanup
    munmap(addr, FILE_SIZE);
    close(fd);
    return 0;
}
