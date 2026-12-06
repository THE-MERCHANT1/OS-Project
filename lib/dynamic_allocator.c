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
	if (va == NULL)
		return 0;

	struct BlockMetaData *block = (struct BlockMetaData *)((uint32)va - META_DATA_SIZE);
	return BLOCK_SIZE(block->level);

	//Comment the following line
	//panic("get_block_size() not implemented");
}

//===========================
// [2] ALLOCATE BLOCK:
//===========================
void *alloc_block(uint32 requiredSize)
{
	//TODO: [PROJECT'26.GM#1] DYNAMIC ALLOCATOR - [2] alloc_block
	if (requiredSize == 0 || requiredSize > DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
		return NULL;

	uint32 totalSize = requiredSize + META_DATA_SIZE;

	uint32 level = BUDDY_LOWER_LEVEL;
	while (BLOCK_SIZE(level) < totalSize)
		level++;

	uint32 pos = level;
	while (pos <= BUDDY_UPPER_LEVEL && LIST_SIZE(&freeBlockLists[pos]) == 0)
		pos++;

	struct BlockMetaData *block;
	if (pos > BUDDY_UPPER_LEVEL)
	{
		void *page = create_buddy_space();
		if (page == NULL)
			return NULL;

		block = (struct BlockMetaData *)page;
		struct BlockMetaData *right = (struct BlockMetaData *)((uint32)page + BLOCK_SIZE(BUDDY_UPPER_LEVEL));
		right->level   = BUDDY_UPPER_LEVEL;
		right->is_free = 1;
		LIST_INSERT_TAIL(&freeBlockLists[BUDDY_UPPER_LEVEL], right);

		pos = BUDDY_UPPER_LEVEL;
	}
	else
	{
		block = LIST_FIRST(&freeBlockLists[pos]);
		LIST_REMOVE(&freeBlockLists[pos], block);
	}

	while (pos > level)
	{
		pos--;
		struct BlockMetaData *right = (struct BlockMetaData *)((uint32)block + BLOCK_SIZE(pos));
		right->level   = pos;
		right->is_free = 1;
		LIST_INSERT_TAIL(&freeBlockLists[pos], right);
	}

	block->level   = level;
	block->is_free = 0;
	return (void *)((uint32)block + META_DATA_SIZE);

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

	struct BlockMetaData *block = (struct BlockMetaData *)((uint32)va - META_DATA_SIZE);
	if (block->is_free)
		return;

	uint32 level = block->level;
	block->is_free = 1;
	LIST_INSERT_TAIL(&freeBlockLists[level], block);

	while (1)
	{
		uint32 blockAddr = (uint32)block;
		uint32 pageStart = ROUNDDOWN(blockAddr, PAGE_SIZE);
		uint32 offset    = blockAddr - pageStart;
		struct BlockMetaData *buddy = (struct BlockMetaData *)(pageStart + (offset ^ BLOCK_SIZE(level)));

		if (!buddy->is_free || buddy->level != level)
			return;

		LIST_REMOVE(&freeBlockLists[level], block);
		LIST_REMOVE(&freeBlockLists[level], buddy);

		if ((uint32)buddy < (uint32)block)
			block = buddy;

		level++;
		block->level   = level;
		block->is_free = 1;

		if (level > BUDDY_UPPER_LEVEL)
		{
			delete_buddy_space((void *)block);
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
void *realloc_block(void *va, uint32 newSize)
{
	//TODO: [PROJECT'26.BONUS#1] KERNEL REALLOC - realloc_block
	if (va == NULL)
		return alloc_block(newSize);

	if (newSize == 0)
	{
		free_block(va);
		return NULL;
	}

	if (newSize > DYN_ALLOC_MAX_BLOCK_SIZE - META_DATA_SIZE)
		return NULL;

	struct BlockMetaData *block = (struct BlockMetaData *)((uint32)va - META_DATA_SIZE);
	uint32 oldLevel  = block->level;
	uint32 oldUsable = BLOCK_SIZE(oldLevel) - META_DATA_SIZE;

	uint32 totalSize = newSize + META_DATA_SIZE;
	uint32 newLevel  = BUDDY_LOWER_LEVEL;
	while (BLOCK_SIZE(newLevel) < totalSize)
		newLevel++;

	if (newLevel == oldLevel)
		return va;

	if (newLevel < oldLevel)
	{
		uint32 lvl = oldLevel;
		while (lvl > newLevel)
		{
			lvl--;
			struct BlockMetaData *right = (struct BlockMetaData *)((uint32)block + BLOCK_SIZE(lvl));
			right->level   = lvl;
			right->is_free = 1;
			LIST_INSERT_TAIL(&freeBlockLists[lvl], right);
		}

		block->level = newLevel;
		return va;
	}

	uint32 pageStart = ROUNDDOWN((uint32)block, PAGE_SIZE);
	uint32 offset    = (uint32)block - pageStart;
	int canGrow      = 1;

	for (uint32 l = oldLevel; l < newLevel; l++)
	{
		if (offset & BLOCK_SIZE(l))
		{
			canGrow = 0;
			break;
		}

		struct BlockMetaData *buddy = (struct BlockMetaData *)(pageStart + offset + BLOCK_SIZE(l));
		if (!buddy->is_free || buddy->level != l)
		{
			canGrow = 0;
			break;
		}
	}

	if (canGrow)
	{
		for (uint32 l = oldLevel; l < newLevel; l++)
		{
			struct BlockMetaData *buddy = (struct BlockMetaData *)(pageStart + offset + BLOCK_SIZE(l));
			LIST_REMOVE(&freeBlockLists[l], buddy);
		}

		block->level = newLevel;
		return va;
	}

	void *newVa = alloc_block(newSize);
	if (newVa == NULL)
		return NULL;

	memcpy(newVa, va, oldUsable);
	free_block(va);
	return newVa;

	//Comment the following line
	//panic("realloc_block() Not implemented yet");
}
