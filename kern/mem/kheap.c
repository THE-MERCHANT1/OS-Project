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
// number of pages
static uint32 allocPagesAt[(KERNEL_HEAP_MAX - KERNEL_HEAP_START) / PAGE_SIZE];

// get index of page in alloc pages at
static uint32 page_index(uint32 va)
{
    return (va - KERNEL_HEAP_START) / PAGE_SIZE;
}

void *create_buddy_space()
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	bool held = holding_kspinlock(&kheapLock);
		if (!held)
			acquire_kspinlock(&kheapLock);

		uint32 va = kheapPageAllocBreak;


		if (va > KERNEL_HEAP_MAX - PAGE_SIZE)
		{
			if (!held) release_kspinlock(&kheapLock);
			return NULL;
		}


		if (alloc_page(ptr_page_directory, va, PERM_WRITEABLE, 0) != 0)
		{
			if (!held) release_kspinlock(&kheapLock);
			return NULL;
		}


		uint32 *tbl;
		struct FrameInfo *fi = get_frame_info(ptr_page_directory, va, &tbl);
		if (fi) fi->va = va;


		allocPagesAt[page_index(va)] = 0xFFFFFFFF;
		kheapPageAllocBreak += PAGE_SIZE;

		if (!held) release_kspinlock(&kheapLock);
		return (void *)va;
	//panic("create_buddy_space() not implemented");
}

void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [5] delete_buddy_space
	//Your code is here
	if (va == NULL)
			return;

		uint32 address = (uint32)va;

		bool held = holding_kspinlock(&kheapLock);
		if (!held)
			acquire_kspinlock(&kheapLock);

		allocPagesAt[page_index(address)] = 0;
		unmap_frame(ptr_page_directory, address);

		if (!held)
			release_kspinlock(&kheapLock);

	//Comment the following line
	//panic("delete_buddy_space() not implemented");
}

/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/

void *kmalloc(unsigned int size)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [6] kmalloc
	if (size == 0)
			return NULL;


		// block allocatot
		if (size + META_DATA_SIZE <= DYN_ALLOC_MAX_BLOCK_SIZE)
		{
			acquire_kspinlock(&kheapLock);
			void *ret = alloc_block(size);
		    release_kspinlock(&kheapLock);
		    return ret;
		}

		// page allocator
		if (size > KERNEL_HEAP_MAX - KERNEL_HEAP_START)
			return NULL;

		uint32 numPages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
		bool held = holding_kspinlock(&kheapLock);

		if (!held) acquire_kspinlock(&kheapLock);

		uint32 totalPages = (kheapPageAllocBreak - KERNEL_HEAP_START) / PAGE_SIZE;
		uint32 exactidx = 0xFFFFFFFF, worstidx = 0xFFFFFFFF, worstlen = 0;
		uint32 i = 0;

		while (i < totalPages)
		{
			uint32 v = allocPagesAt[i];
			if (v == 0xFFFFFFFF) { i++; continue; }
			if (v != 0)          { i += v; continue; }

			uint32 start = i;
			while (i < totalPages && allocPagesAt[i] == 0)
				i++;
			uint32 len = i - start;

			if (len == numPages) { exactidx = start; break; }
			if (len > numPages && len > worstlen) { worstlen = len; worstidx = start; }
		}

		uint32 idx = (exactidx != 0xFFFFFFFF) ? exactidx : worstidx;
		int extend = 0;
		if (idx == 0xFFFFFFFF)
		{
			if (numPages > (KERNEL_HEAP_MAX - kheapPageAllocBreak) / PAGE_SIZE)
			{
				if (!held) release_kspinlock(&kheapLock);
				return NULL;
			}
			idx = totalPages;
			extend = 1;
		}

		uint32 va = KERNEL_HEAP_START + idx * PAGE_SIZE;
		for (uint32 p = 0; p < numPages; p++)
		{
			uint32 pva = va + p * PAGE_SIZE;
			if (alloc_page(ptr_page_directory, pva, PERM_WRITEABLE, 0) != 0)
			{
				for (uint32 q = 0; q < p; q++)
					unmap_frame(ptr_page_directory, va + q * PAGE_SIZE);
				if (!held) release_kspinlock(&kheapLock);
				return NULL;
			}
			uint32 *tbl;
			struct FrameInfo *fi = get_frame_info(ptr_page_directory, pva, &tbl);
			if (fi) fi->va = pva;
		}

		if (extend)
			kheapPageAllocBreak += numPages * PAGE_SIZE;
		allocPagesAt[idx] = numPages;

		if (!held) release_kspinlock(&kheapLock);
		return (void*)va;

	/*EFFICIENT IMPLEMENTATION ~O(#FREE BLOCKS + #ALLOCATED PAGES) IS REQUIRED */
	//panic("kfree: address was not allocated");   // also catches double free

}

void kfree(void *virtual_address)
{
	//TODO: [PROJECT'26.GM#2] KERNEL HEAP - [7] kfree
	//Your code is here
	if (virtual_address == NULL)
		return;

	uint32 va = (uint32)virtual_address;

	bool held = holding_kspinlock(&kheapLock);
	if (!held)
		acquire_kspinlock(&kheapLock);

	if (va < KERNEL_HEAP_START || va >= kheapPageAllocBreak)
		panic("kfree: invalid address");

	uint32 pageVA = ROUNDDOWN(va, PAGE_SIZE);
	uint32 idx = page_index(pageVA);

	if (allocPagesAt[idx] == 0xFFFFFFFF)
	{
		free_block(virtual_address);
		if (!held)
			release_kspinlock(&kheapLock);
		return;
	}

	if (va != pageVA)
		panic("address not page aligned");

	uint32 num_pages = allocPagesAt[idx];
	if (num_pages == 0)
		panic("address not allocated");

	for (uint32 i = 0; i < num_pages; i++)
		unmap_frame(ptr_page_directory, pageVA + i * PAGE_SIZE);

	allocPagesAt[idx] = 0;

	if (pageVA + num_pages * PAGE_SIZE == kheapPageAllocBreak)
	{
		// Walk pages from the start up to the current break to find where usage actually ends
		uint32 total = (kheapPageAllocBreak - KERNEL_HEAP_START) / PAGE_SIZE;
		uint32 lastEndused = 0;
		uint32 current_page = 0;

		while (current_page < total)
		{
			uint32 v = allocPagesAt[current_page];

			if (v == 0xFFFFFFFF)
			{
				current_page++;
				lastEndused = current_page;
			}
			else if (v != 0)
			{
				current_page += v;
				lastEndused = current_page;
			}
			else
			{
				current_page++;
			}
		}

		kheapPageAllocBreak = KERNEL_HEAP_START + lastEndused * PAGE_SIZE;
	}

	if (!held)
		release_kspinlock(&kheapLock);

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
	if (PPN(physical_address) >= number_of_frames)
			return 0;

		struct FrameInfo *ptr_frame_info = to_frame_info(physical_address);

		if (ptr_frame_info->va == 0)
			return 0;
		return ptr_frame_info->va + PGOFF(physical_address);
	//panic("kheap_virtual_address() is not implemented yet...!!");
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
void *krealloc(void *virtual_address, uint32 new_size)
{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - krealloc
	//Your code is here
	if (virtual_address == NULL)
			return kmalloc(new_size);

		if (new_size == 0)
		{
			kfree(virtual_address);
			return NULL;
		}

		uint32 va = (uint32)virtual_address;

		bool held = holding_kspinlock(&kheapLock);
		if (!held)
			acquire_kspinlock(&kheapLock);

		if (va < KERNEL_HEAP_START || va >= kheapPageAllocBreak)
			panic("invalid address");

		uint32 pageVA = ROUNDDOWN(va, PAGE_SIZE);
		uint32 idx = page_index(pageVA);
		uint32 old_sz;
		void *new_va;

		if (allocPagesAt[idx] == 0xFFFFFFFF)
		{
			old_sz = get_block_size(virtual_address) - META_DATA_SIZE;

			if (new_size <= DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
			{
				new_va = realloc_block(virtual_address, new_size);
				if (!held)
					release_kspinlock(&kheapLock);
				return new_va;
			}
		}
		else
		{
			if (va != pageVA)
				panic("address not page aligned");

			uint32 old_pages = allocPagesAt[idx];
			if (old_pages == 0)
				panic("address not allocated");

			uint32 new_pages = ROUNDUP(new_size, PAGE_SIZE) / PAGE_SIZE;
			old_sz = old_pages * PAGE_SIZE;

			if (new_pages == old_pages)
			{
				if (!held)
					release_kspinlock(&kheapLock);
				return virtual_address;
			}

			if (new_pages < old_pages && new_size > DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
			{
				for (uint32 i = new_pages; i < old_pages; i++)
					unmap_frame(ptr_page_directory, pageVA + i * PAGE_SIZE);

				allocPagesAt[idx] = new_pages;

				if (!held)
					release_kspinlock(&kheapLock);
				return virtual_address;
			}
		}

		new_va = kmalloc(new_size);
		if (new_va != NULL)
		{
			uint32 copy_size = old_sz;
			if (new_size < old_sz)
				copy_size = new_size;

			memcpy(new_va, virtual_address, copy_size);
			kfree(virtual_address);
		}

		if (!held)
			release_kspinlock(&kheapLock);

		return new_va;


	//Comment the following line
	//panic("krealloc() is not implemented yet...!!");
}


