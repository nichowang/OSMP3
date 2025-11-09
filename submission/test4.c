// test4: fork and check copy-on-write

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <string.h>

#define SYS_readMMU 181
#define PTE_PRESENT (1UL << 0)
#define PTE_RW      (1UL << 1)
#define BUFSZ (4*1024)

// wrapper for readMMU syscall
long readMMU(unsigned long vaddr, unsigned long *pml4e, unsigned long *pdpte,
             unsigned long *pde, unsigned long *pte) {
    return syscall(SYS_readMMU, vaddr, pml4e, pdpte, pde, pte);
}

// print PTE with physical address and permission bits
void print_pte(const char *label, unsigned long pte) {
    if(pte==0) {
        printf("%s: no mapping\n", label);
        return;
    }
    printf("%s: pte=0x%lx phys=0x%lx P=%d RW=%d\n",
           label, pte, (pte>>12)<<12,
           (pte & PTE_PRESENT)?1:0, (pte & PTE_RW)?1:0);
}

int main() {
    char *buf;
    unsigned long vaddr;
    unsigned long pml4e, pdpte, pde, pte_before, pte_after;
    pid_t pid;

    // allocate buffer and fill with pattern
    buf = malloc(BUFSZ);
    if(!buf) {
        perror("malloc");
        return 1;
    }
    memset(buf, 0xAA, BUFSZ);
    vaddr = (unsigned long)buf;

    // check PTE before fork
    readMMU(vaddr, &pml4e, &pdpte, &pde, &pte_before);
    printf("before fork:\n");
    print_pte("parent", pte_before);

    // fork to create child process
    pid = fork();
    if(pid < 0) {
        perror("fork");
        return 1;
    }

    if(pid == 0) {
        // child process
        sleep(1);
        unsigned long pte_child;
        // check if COW changed the PTE
        readMMU(vaddr, &pml4e, &pdpte, &pde, &pte_child);
        printf("after fork (child %d):\n", getpid());
        print_pte("child", pte_child);
        exit(0);
    } else {
        // parent process
        readMMU(vaddr, &pml4e, &pdpte, &pde, &pte_after);
        printf("after fork (parent %d):\n", getpid());
        print_pte("parent", pte_after);
        wait(NULL);
        free(buf);
    }
    return 0;
}
