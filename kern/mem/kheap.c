#include "kheap.h"

#include <inc/memlayout.h>
#include <inc/dynamic_allocator.h>
#include <kern/conc/sleeplock.h>
#include <kern/proc/user_environment.h>
#include <kern/mem/memory_manager.h>
#include "../conc/kspinlock.h"
#include "../conc/ksemaphore.h"
#include <kern/cpu/cpu.h>
#include <kern/mem/paging_helpers.h>
#include <kern/conc/kspinlock.h>
struct kspinlock kheapLock;
/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [0] GIVEN FUNCTIONS
//==============================================
// [1] INITIALIZE KERNEL HEAP:
//==============================================
void kheap_init()
{
	//==================================================================================
	//DON'T CHANGE THESE LINES==========================================================
	//==================================================================================
	{
		buddy_init();
		set_kheap_strategy(KHP_PLACE_CUSTOMFIT);
		kheapPageAllocStart = KERNEL_HEAP_START;
		kheapPageAllocBreak = KERNEL_HEAP_START;
	}
	//==================================================================================
	//==================================================================================
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/
// No. of pages
static uint32 allocPagesAt[(KERNEL_HEAP_MAX - KERNEL_HEAP_START) / PAGE_SIZE];

// get index of page in al./.locpagesat
static uint32 page_index(uint32 va)
{
    return (va - KERNEL_HEAP_START) / PAGE_SIZE;
}

void *create_buddy_space()
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	uint32 va = kheapPageAllocBreak;

	        if (va > KERNEL_HEAP_MAX - PAGE_SIZE)
	            return NULL;

	        int ret = alloc_page(ptr_page_directory, va, PERM_WRITEABLE, 1);
	        if (ret != 0)
	            return NULL;

	        allocPagesAt[page_index(va)] = 0xFFFFFFFF;

	        kheapPageAllocBreak += PAGE_SIZE;

	        return (void*)va;
	//panic("create_buddy_space() not implemented");
}

void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	if (va == NULL)return;

    uint32 address = (uint32)va;
    acquire_kspinlock(&kheapLock);
    allocPagesAt[page_index(address)] = 0;
    unmap_frame(ptr_page_directory, address);
    release_kspinlock(&kheapLock);

	//Comment the following line
	//panic("delete_buddy_space() not implemented");
}

/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/

void *kmalloc(unsigned int size)   //fe error hena
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [6] kmalloc
	if (size == 0)
			return NULL;

    if (size <= DYN_ALLOC_MAX_BLOCK_SIZE)
			return alloc_block(size);

	if (size > KERNEL_HEAP_MAX - KERNEL_HEAP_START)
			return NULL;

	uint32 numPages   = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
	uint32 totalPages = (kheapPageAllocBreak - KERNEL_HEAP_START) / PAGE_SIZE;

	uint32 exactidx = 0xFFFFFFFF;
    uint32 worstidx = 0xFFFFFFFF;
    uint32 worstlen = 0;
	uint32 i = 0;
	while (i < totalPages)
	{
	   uint32 v = allocPagesAt[i];
	        if (v == 0xFFFFFFFF) { i++; continue;}      //buddy page
	        if (v != 0)          { i += v; continue;}

	        uint32 start = i;
	               while (i < totalPages && allocPagesAt[i] == 0)  // b
	                   i++;
	        uint32 len = i - start;
	        if (len == numPages) { exactidx = start; break; }
	//Comment the following line
    kpanic_into_prompt("kmalloc() is not implemented yet...!!");

	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #ALLOCATED PAGES) IS REQUIRED */
}

void kfree(void* virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [7] kfree
	//Your code is here
	uint32 va = (uint32)virtual_address;

		if (va < KERNEL_HEAP_START || va >= kheapPageAllocBreak)
			panic("kfree: invalid address");

		uint32 pageVA = ROUNDDOWN(va, PAGE_SIZE);
		uint32 idx = page_index(pageVA);

		// CASE 1: the page is a buddy page -> small block
		if (allocPagesAt[idx] == 0xFFFFFFFF)
		{
			free_block(virtual_address);     // ASSUMED name: the free function in your buddy file
			return;
		}

		// CASE 2: page allocation
		if (va != pageVA)
			panic("kfree: address is not page aligned");

		uint32 num_pages = allocPagesAt[idx];
		if (num_pages == 0)
			panic("kfree: address was not allocated");   // also catches double free

		for (uint32 i = 0; i < num_pages; i++)
			unmap_frame(ptr_page_directory, pageVA + i * PAGE_SIZE);

		allocPagesAt[idx] = 0;
	//Comment the following
	//panic("kfree() not implemented");
	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #FREED PAGES) IS REQUIRED */
}

unsigned int kheap_physical_address(unsigned int virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [8] kheap_physical_address
	//Your code is here
	uint32 *ptr_page_table = NULL;


	 int ret_val = get_page_table(ptr_page_directory, virtual_address, &ptr_page_table);
	 if (ret_val == TABLE_NOT_EXIST || ptr_page_table == NULL)
	        return 0;

	    uint32 pte = ptr_page_table[PTX(virtual_address)];

	    if ((pte & PERM_PRESENT) != PERM_PRESENT)
	        return 0;
	    return EXTRACT_ADDRESS(pte) + PGOFF(virtual_address);
	//Comment the following line
	//panic("kheap_physical_address() is not implemented yet...!!");

	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

unsigned int kheap_virtual_address(uint32 physical_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [9] kheap_virtual_address
	//Your code is here
	 struct FrameInfo *ptr_frame_info = to_frame_info(physical_address);

	    if (ptr_frame_info->va == 0)
	    {
	    	return 0;
	    }
	    return ptr_frame_info->va + PGOFF(physical_address);
	//panic("kheap_virtual_address() is not implemented yet...!!");

	/*EFFICIENT IMPLEMENTATION ~O(1) IS REQUIRED */
}

//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//
// krealloc():

//	Attempts to resize the allocated space at "virtual_address" to "new_size" bytes,
//	possibly moving it in the heap.
//	If successful, returns the new virtual_address, in which case the old virtual_address must no longer be accessed.
//	On failure, returns a null pointer, and the old virtual_address remains valid.

//	A call with virtual_address = null is equivalent to kmalloc().
//	A call with new_size = zero is equivalent to kfree().
//void *krealloc(void *virtual_address, uint32 new_size)
//{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - krealloc
	//Your code is here
	//Comment the following line
	//panic("krealloc() is not implemented yet...!!");

//}
