// test1: read PTE for main() function

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/syscall.h>

#define SYS_readMMU  181
#define SYS_writeMMU 182
#define SYS_allocPage 183
#define SYS_freePage 184

// PTE bit definitions from intel manual
#define PTE_PRESENT  (1UL << 0)
#define PTE_RW       (1UL << 1)
#define PTE_USER     (1UL << 2)
#define PTE_ACCESSED (1UL << 5)
#define PTE_DIRTY    (1UL << 6)
#define PTE_NX       (1UL << 63)

// wrapper for readMMU syscall
long readMMU(unsigned long vaddr, unsigned long *pml4e, unsigned long *pdpte,
             unsigned long *pde, unsigned long *pte) {
    return syscall(SYS_readMMU, vaddr, pml4e, pdpte, pde, pte);
}

// print PTE information
void print_pte(unsigned long pte) {
    if (pte == 0) {
        printf("no mapping\n");
        return;
    }
    // check each bit
    printf("Present: %d\n", (pte & PTE_PRESENT) ? 1 : 0);
    printf("RW: %d\n", (pte & PTE_RW) ? 1 : 0);
    printf("User: %d\n", (pte & PTE_USER) ? 1 : 0);
    printf("Accessed: %d\n", (pte & PTE_ACCESSED) ? 1 : 0);
    printf("Dirty: %d\n", (pte & PTE_DIRTY) ? 1 : 0);
    printf("NX: %d\n", (pte & PTE_NX) ? 1 : 0);
    // extract physical address (bits 12-51)
    printf("Phys addr: 0x%lx\n", (pte >> 12) << 12);
}

int main() {
    unsigned long pml4e, pdpte, pde, pte;
    unsigned long main_addr = (unsigned long)&main;

    printf("main() at: 0x%lx\n", main_addr);

    // call readMMU to get page table entries
    if (readMMU(main_addr, &pml4e, &pdpte, &pde, &pte) != 0) {
        fprintf(stderr, "readMMU failed\n");
        return 1;
    }

    // print all entries
    printf("PML4E: 0x%lx\n", pml4e);
    printf("PDPTE: 0x%lx\n", pdpte);
    printf("PDE: 0x%lx\n", pde);
    printf("PTE: 0x%lx\n", pte);

    print_pte(pte);
    return 0;
}
