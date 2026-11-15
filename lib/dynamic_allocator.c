/*
 * dynamic_allocator.c
 *
 *  Created on: Sep 21, 2023
 *      Author: HP
 */
#include <inc/assert.h>
#include <inc/string.h>
#include "../inc/dynamic_allocator.h"

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [0] GIVEN FUNCTIONS
//==================================
// [1] INITIALIZE BUDDY FREE LISTS:
//==================================
void buddy_init()
{
	//panic("buddy_init is not implemented yet");

	for (int l = BUDDY_LOWER_LEVEL; l <= BUDDY_UPPER_LEVEL; ++l)
	{
		LIST_INIT(&(freeBlockLists[l]));
	}
}
//====================================
// [2] PRINT SIZE OF FREE LISTS:
//====================================
void PrintFreeBlockLists()
{
	for (int i = BUDDY_LOWER_LEVEL; i <= BUDDY_UPPER_LEVEL; ++i)
	{
		cprintf("Level#%d: %d\n", i, LIST_SIZE(&freeBlockLists[i]));
	}
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//
//===========================
// [1] GET BLOCK SIZE:
//===========================
__inline__ uint32 get_block_size(void *va)
{
	//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [1] get_block_size
	//Your code is here
	if(va == NULL)
	{
		return 0;
	}
	struct BlockMetaData *meta =(struct BlockMetaData *)((uint32)va - META_DATA_SIZE);
	return BLOCK_SIZE(meta->level);
}
	//Comment the following line
	//panic("get_block_size() not implemented"
//===========================
// [2] ALLOCATE BLOCK:
//===========================
void *alloc_block(uint32 requiredSize)
{
	//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [2] alloc_block
		//Your code is here
		if (requiredSize == 0 || requiredSize > DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
			return NULL;

		uint32 total = requiredSize + META_DATA_SIZE;

		// Find the suitable level
		uint32 level = BUDDY_LOWER_LEVEL;
		while (BLOCK_SIZE(level) < total)
			level++;



		// Find the nearest non-empty list at this level or above
		uint32 pos = level;
		while (pos <= BUDDY_UPPER_LEVEL && LIST_SIZE(&freeBlockLists[pos]) == 0)
			pos++;

		// CASE 1: no block exists -> get a page from the OS and split it into two buddies
		if (pos > BUDDY_UPPER_LEVEL)
		{
			void *page = create_buddy_space();
			if (page == NULL)
			{

				return NULL;                                  // CASE 3: no memory
			}

			struct BlockMetaData *left  = (struct BlockMetaData *)page;
			struct BlockMetaData *right = (struct BlockMetaData *)((uint32)page + BLOCK_SIZE(BUDDY_UPPER_LEVEL));

			left->level  = BUDDY_UPPER_LEVEL;  left->is_free  = 1;
			right->level = BUDDY_UPPER_LEVEL;  right->is_free = 1;

			LIST_INSERT_TAIL(&freeBlockLists[BUDDY_UPPER_LEVEL], left);
			LIST_INSERT_TAIL(&freeBlockLists[BUDDY_UPPER_LEVEL], right);
			pos = BUDDY_UPPER_LEVEL;
		}

		// Split down until the desired level is reached
		while (pos > level)
		{
			struct BlockMetaData *blk = LIST_FIRST(&freeBlockLists[pos]);
			LIST_REMOVE(&freeBlockLists[pos], blk);

			pos--;
			struct BlockMetaData *left  = blk;
			struct BlockMetaData *right = (struct BlockMetaData *)((uint32)blk + BLOCK_SIZE(pos));

			left->level  = pos;  left->is_free  = 1;
			right->level = pos;  right->is_free = 1;

			LIST_INSERT_TAIL(&freeBlockLists[pos], left);
			LIST_INSERT_TAIL(&freeBlockLists[pos], right);
		}

		// CASE 2: a block exists -> allocate it & update the data structures
		struct BlockMetaData *blk = LIST_FIRST(&freeBlockLists[level]);
		LIST_REMOVE(&freeBlockLists[level], blk);
		blk->is_free = 0;


		return (void *)((uint32)blk + META_DATA_SIZE);

	//Comment the following line
	//panic("alloc_block() not implemented");
}

//===================================================
// [3] FREE BLOCK WITH COALESCING:
//===================================================
void free_block(void *va)
{
	//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [3] free_block
	if (va == NULL)
			return;

	struct BlockMetaData *block =
			(struct BlockMetaData *)  ((uint32)va - META_DATA_SIZE);


	if (block-> is_free)

		return;
	uint32 level = block->level;

	block->is_free = 1;
	LIST_INSERT_TAIL(&freeBlockLists[level], block);

	while (1)
		{
		uint32 blockAddr = (uint32)block;
				uint32 pageStart = ROUNDDOWN(blockAddr, PAGE_SIZE);
				uint32 offset    = blockAddr - pageStart;
				struct BlockMetaData *buddy =
					(struct BlockMetaData *)(pageStart + (offset ^ BLOCK_SIZE(level)));

			if (!buddy->is_free || buddy->level != level)
						return;

			LIST_REMOVE(&freeBlockLists[level], block);
			LIST_REMOVE(&freeBlockLists[level], buddy);

			if ((uint32)buddy < (uint32)block)
			{	block = buddy;}
					level++;
					block->level = level;
					block->is_free = 1;
					if (level > BUDDY_UPPER_LEVEL)
							{
						delete_buddy_space((void *)block);   //retyrn page to page allocator
								return;
							}
					LIST_INSERT_TAIL(&freeBlockLists[level], block);
		}
	//Comment the following line
   //panic("free_block() not implemented");
}

//=================================================================================//
//============================== BONUS FUNCTION ===================================//
//=================================================================================//

//===========================
// [1] REALLOCATE BLOCK:
//===========================
//void *realloc_block(void* va, uint32 newSize)
//{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - realloc_block

	//Comment the following line
	//panic("realloc_block() Not implemented yet");
//}
