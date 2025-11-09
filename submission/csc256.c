

#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/mm.h>
#include <linux/sched.h>
#include <linux/uaccess.h>
#include <asm/pgtable.h>
#include <asm/page.h>
#include <asm/tlbflush.h>

// read page table entries for a virtual address
// stores entries at each level into user space pointers
SYSCALL_DEFINE5(readMMU,
		unsigned long, vaddr,
		unsigned long *, pml4ep,
		unsigned long *, pdptep,
		unsigned long *, pdep,
		unsigned long *, ptep)
{
	struct mm_struct *mm;
	pgd_t *pgd;
	p4d_t *p4d;
	pud_t *pud;
	pmd_t *pmd;
	pte_t *pte;
	unsigned long pml4e_val = 0;
	unsigned long pdpte_val = 0;
	unsigned long pde_val = 0;
	unsigned long pte_val = 0;

	// get current process memory descriptor
	mm = current->mm;
	if (!mm)
		return -1;

	// start walking page table from top level

	// PGD level (PML4 in intel manual)
	pgd = pgd_offset(mm, vaddr);
	if (pgd_none(*pgd) || pgd_bad(*pgd)) {
		// entry not present, return zeros
		if (copy_to_user(pml4ep, &pml4e_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdptep, &pdpte_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdep, &pde_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(ptep, &pte_val,
				 sizeof(unsigned long)))
			return -1;
		return 0;
	}
	// read entry directly by casting to unsigned long pointer
	pml4e_val = *(unsigned long *)pgd;

	// P4D level
	p4d = p4d_offset(pgd, vaddr);
	if (p4d_none(*p4d) || p4d_bad(*p4d)) {
		if (copy_to_user(pml4ep, &pml4e_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdptep, &pdpte_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdep, &pde_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(ptep, &pte_val,
				 sizeof(unsigned long)))
			return -1;
		return 0;
	}
	pdpte_val = *(unsigned long *)p4d;

	// PUD level (PDPT)
	pud = pud_offset(p4d, vaddr);
	if (pud_none(*pud) || pud_bad(*pud)) {
		if (copy_to_user(pml4ep, &pml4e_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdptep, &pdpte_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdep, &pde_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(ptep, &pte_val,
				 sizeof(unsigned long)))
			return -1;
		return 0;
	}
	pdpte_val = *(unsigned long *)pud;

	// PMD level (PD)
	pmd = pmd_offset(pud, vaddr);
	if (pmd_none(*pmd) || pmd_bad(*pmd)) {
		if (copy_to_user(pml4ep, &pml4e_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdptep, &pdpte_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdep, &pde_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(ptep, &pte_val,
				 sizeof(unsigned long)))
			return -1;
		return 0;
	}
	pde_val = *(unsigned long *)pmd;

	// PTE level (final level)
	pte = pte_offset_kernel(pmd, vaddr);
	if (!pte || pte_none(*pte)) {
		if (copy_to_user(pml4ep, &pml4e_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdptep, &pdpte_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(pdep, &pde_val,
				 sizeof(unsigned long)) ||
		    copy_to_user(ptep, &pte_val,
				 sizeof(unsigned long)))
			return -1;
		return 0;
	}
	pte_val = *(unsigned long *)pte;

	// copy all values back to user space
	if (copy_to_user(pml4ep, &pml4e_val, sizeof(unsigned long)) ||
	    copy_to_user(pdptep, &pdpte_val, sizeof(unsigned long)) ||
	    copy_to_user(pdep, &pde_val, sizeof(unsigned long)) ||
	    copy_to_user(ptep, &pte_val, sizeof(unsigned long)))
		return -1;

	return 0;
}

// write to page table entries
// modifies page table for given virtual address
SYSCALL_DEFINE5(writeMMU,
		unsigned long, vaddr,
		unsigned long, pml4e,
		unsigned long, pdpte,
		unsigned long, pde,
		unsigned long, pte_new)
{
	struct mm_struct *mm;
	pgd_t *pgd;
	p4d_t *p4d;
	pud_t *pud;
	pmd_t *pmd;
	pte_t *pte_ptr;

	mm = current->mm;
	if (!mm)
		return -1;

	// need write lock on memory descriptor
	down_write(&mm->mmap_sem);

	// update PGD if value provided
	pgd = pgd_offset(mm, vaddr);
	if (pml4e != 0)
		*(unsigned long *)pgd = pml4e;
	if (pgd_none(*pgd) || pgd_bad(*pgd)) {
		up_write(&mm->mmap_sem);
		// flush TLB entry for this address
		flush_tlb_mm_range(mm, vaddr, vaddr + PAGE_SIZE,
				   PAGE_SHIFT, false);
		return 0;
	}

	// update P4D if value provided
	p4d = p4d_offset(pgd, vaddr);
	if (pdpte != 0)
		*(unsigned long *)p4d = pdpte;
	if (p4d_none(*p4d) || p4d_bad(*p4d)) {
		up_write(&mm->mmap_sem);
		flush_tlb_mm_range(mm, vaddr, vaddr + PAGE_SIZE,
				   PAGE_SHIFT, false);
		return 0;
	}

	// update PUD if value provided
	pud = pud_offset(p4d, vaddr);
	if (pdpte != 0 && p4d_none(*p4d))
		*(unsigned long *)pud = pdpte;
	if (pud_none(*pud) || pud_bad(*pud)) {
		up_write(&mm->mmap_sem);
		flush_tlb_mm_range(mm, vaddr, vaddr + PAGE_SIZE,
				   PAGE_SHIFT, false);
		return 0;
	}

	// update PMD if value provided
	pmd = pmd_offset(pud, vaddr);
	if (pde != 0)
		*(unsigned long *)pmd = pde;
	if (pmd_none(*pmd) || pmd_bad(*pmd)) {
		up_write(&mm->mmap_sem);
		flush_tlb_mm_range(mm, vaddr, vaddr + PAGE_SIZE,
				   PAGE_SHIFT, false);
		return 0;
	}

	// update PTE if value provided
	pte_ptr = pte_offset_kernel(pmd, vaddr);
	if (!pte_ptr) {
		up_write(&mm->mmap_sem);
		return -1;
	}
	if (pte_new != 0)
		*(unsigned long *)pte_ptr = pte_new;

	up_write(&mm->mmap_sem);

	// flush TLB to ensure changes visible
	flush_tlb_mm_range(mm, vaddr, vaddr + PAGE_SIZE,
			   PAGE_SHIFT, false);
	return 0;
}

// allocate a physical page
// returns physical address of allocated page
SYSCALL_DEFINE0(allocPage)
{
	unsigned long vaddr;
	unsigned long physaddr;

	// allocate one page, zero it out
	vaddr = __get_free_page(GFP_KERNEL | __GFP_ZERO);
	if (!vaddr)
		return -1;

	// convert to physical address
	physaddr = __pa(vaddr);
	return (long)physaddr;
}

// free a physical page
// takes physical address as argument
SYSCALL_DEFINE1(freePage, long, physaddr)
{
	unsigned long vaddr;

	// validate input
	if (physaddr < 0)
		return -EINVAL;

	// convert back to virtual address
	vaddr = (unsigned long)__va(physaddr);
	if (!virt_addr_valid(vaddr))
		return -EINVAL;

	// free the page
	free_page(vaddr);
	return 0;
}
