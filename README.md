# CSC256 MP3 - MMU and Page Table Management

Implementation of custom Linux kernel system calls for page table inspection and manipulation.

## Overview

This project implements four new system calls in the Linux kernel (5.4.284) to read and modify page table entries, allowing user-space programs to examine and manipulate virtual-to-physical memory mappings.

## System Calls Implemented

### 1. `readMMU` (syscall 181)
Reads page table entries for a given virtual address across all 4 levels of the x86-64 page table hierarchy (PML4, PDPT, PD, PT).

### 2. `writeMMU` (syscall 182)
Modifies page table entries for a given virtual address, allowing remapping of virtual addresses to different physical pages.

### 3. `allocPage` (syscall 183)
Allocates a physical page and returns its physical address.

### 4. `freePage` (syscall 184)
Frees a previously allocated physical page.

## Implementation Details

- **Direct PTE access**: Uses direct pointer dereferencing (`*(unsigned long *)pte`) instead of kernel helper functions to satisfy assignment requirements
- **TLB management**: Properly flushes TLB entries after page table modifications using `flush_tlb_mm_range()`
- **Memory safety**: Uses `copy_to_user()` for safe kernel-to-userspace data transfer
- **Locking**: Implements proper read/write locks on memory descriptors during modifications

## Test Programs

### test1.c - Main Function PTE Inspection
Reads and displays the page table entry for the `main()` function, demonstrating that code pages are read-only.

**Key findings:**
- Code segment pages have Present=1, RW=0 (read-only)
- Prevents accidental modification of executable instructions

### test2.c - Demand Paging with mmap
Creates a 16KB file and maps it with `mmap()`, demonstrating demand paging behavior.

**Key findings:**
- After `mmap()`: PTE=0 (page not present)
- After first access: PTE becomes non-zero (page fault triggers allocation)
- Confirms lazy memory allocation

### test3.c - Page Remapping
Maps two different files to virtual addresses A and B, then remaps B to point to A's physical page using `writeMMU()`.

**Key findings:**
- Successfully remapped B to A's physical page
- Writes to A are visible when reading from B
- Multiple virtual addresses can map to the same physical page

### test4.c - Copy-on-Write After fork()
Allocates a buffer, calls `fork()`, and examines page table entries in both parent and child processes.

**Key findings:**
- Before fork: RW=1 (writable)
- After fork: RW=0 in both parent and child (read-only)
- Same physical address in both processes
- Demonstrates kernel's COW optimization

## Files

```
submission/
├── csc256.c          # Kernel system call implementations
├── test1.c           # Main function PTE test
├── test2.c           # Demand paging test
├── test3.c           # Page remapping test
├── test4.c           # Copy-on-write test
├── answers.pdf       # Detailed answers to assignment questions
└── mp3_submission.zip # Complete submission package
```

## Compilation & Testing

### Kernel Compilation
```bash
cd csc256-MMU/linux-5.4.284
cp ../../submission/csc256.c kernel/csc256.c
make -j8
```

### Running Tests in QEMU
```bash
cd csc256-MMU
./runqemu.sh linux-5.4.284/arch/x86/boot/bzImage

# Inside QEMU VM:
mount -t msdos /dev/sdb1 /mnt
cd /mnt
./test1
./test2
./test3
./test4
```

## Technical Requirements Met

✅ No forbidden kernel helper functions (`pgd_val()`, `set_pte()`, etc.)
✅ All lines ≤ 80 columns
✅ Direct pointer access for PTE read/write
✅ Proper TLB flushing
✅ All test programs demonstrate required functionality

## Assignment Questions Answered

See `answers.pdf` for detailed explanations of:
1. Page permissions for code segments
2. Demand paging behavior with mmap
3. Virtual-to-physical remapping using writeMMU
4. Copy-on-write mechanism in fork()

## Author

NCSU CSC256 - Operating Systems
Fall 2025
