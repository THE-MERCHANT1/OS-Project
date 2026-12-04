#include <inc/lib.h>

/************************************************************************************/
//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
//TODO: [PROJECT'26.IM#2] USER HEAP - [0] GIVEN FUNCTION
int __firstTimeFlag = 1;
#define uh_free  1
#define uh_allocate 2
#define uh_buddy 3
#define uh_make(type, length) (((type) << 24) | (length))
#define uh_type(n) ((n) >> 24)
#define uh_length(i)  ((i) & 0xFFFFFF)
static uint32 userheap_pages[NUM_OF_UHEAP_PAGES];


static uint32 userheap_index(uint32 index){
	return (index - USER_HEAP_START) / PAGE_SIZE;
}
static uint32 userheap_add(uint32 index){
	return USER_HEAP_START + index * PAGE_SIZE;
}

static bool uheapMaybeFree = 0;

static uint32 how_to_fit(uint32 pages){
	if (!uheapMaybeFree)
		return 0xFFFFFFFF;

	uint32 total = userheap_index(uheapPageAllocBreak);
	uint32 worstindex = 0xFFFFFFFF;
	uint32 worstlength = 0;
	bool sawFree = 0;
	uint32 i = 0;

	while (i < total){
		uint32 n = userheap_pages[i];
		uint32 length = uh_length(n);
		if (uh_type(n) == uh_free)
		{
			sawFree = 1;
			if (length == pages)
				return i;
			if (length > pages && length > worstlength){
				worstlength = length;
				worstindex = i;
			}
		}
		i += length;
	}
	if (!sawFree)
		uheapMaybeFree = 0;
	return worstindex;
}
void uheap_init()
{
	if(__firstTimeFlag)
	{
		buddy_init();
		uheapPlaceStrategy = sys_get_uheap_strategy();
		uheapPageAllocStart = USER_HEAP_START;
		uheapPageAllocBreak = USER_HEAP_START;
		__firstTimeFlag = 0;
	}
}
/************************************************************************************/

//==================================================================================//
//============================ REQUIRED FUNCTIONS ==================================//
//==================================================================================//

/**************************************************/
/* BLOCK ALLOCATOR */
/**************************************************/
//=================================
// [1] CREATE NEW BUDDY SPACE:
//=================================
void* create_buddy_space()
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [1] create_buddy_space
	uint32 index = how_to_fit(1);
	if (index != 0xFFFFFFFF){
			uint32 total = uh_length(userheap_pages[index]);
			userheap_pages[index] = uh_make(uh_buddy, 1);
			if (total > 1){
				userheap_pages[index + 1] = uh_make(uh_free, total- 1);
				userheap_pages[index + total - 1] = uh_make(uh_free, total-  1);
			}
	}
	else{
		if (uheapPageAllocBreak + PAGE_SIZE > USER_HEAP_MAX)
			return NULL;

		index = userheap_index(uheapPageAllocBreak);
		userheap_pages[index] = uh_make(uh_buddy, 1);
		uheapPageAllocBreak += PAGE_SIZE;
	}
	uint32 virtualadd = userheap_add(index);
	sys_allocate_user_mem(virtualadd, PAGE_SIZE);
	return (void*)virtualadd;
	//Comment the following line
//	panic("create_buddy_space() is not implemented yet...!!");
}
//=================================
// [2] DELETE EXISTING BUDDY SPACE:
//=================================
void  delete_buddy_space(void *va)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [2] delete_buddy_space
	uint32 address = (uint32)va;
		uint32 address_index = userheap_index(address);
		uint32 total = userheap_index(uheapPageAllocBreak);
		uint32 start = address_index;
		uint32 length = 1;
		sys_free_user_mem(address, PAGE_SIZE);

		if (address_index > 0 && uh_type(userheap_pages[address_index - 1]) == uh_free){
			uint32 prev = uh_length(userheap_pages[address_index - 1]);
			start = address_index - prev;
			length += prev;
		}
		if (address_index + 1 < total && uh_type(userheap_pages[address_index + 1]) == uh_free){
			length += uh_length(userheap_pages[address_index + 1]);
		}
		if (start + length == total){
			uheapPageAllocBreak = userheap_add(start);
		}
		else{
			userheap_pages[start] = uh_make(uh_free, length);
			userheap_pages[start + length - 1] = uh_make(uh_free, length);
		}
	//Comment the following line
//	panic("delete_buddy_space() is not implemented yet...!!");
}

/**************************************************/
/* PAGE ALLOCATOR */
/**************************************************/
//=================================
// [3] ALLOCATE SPACE IN USER HEAP:
//=================================

void* malloc(uint32 size)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================
	//TODO: [PROJECT'26.IM#2] USER HEAP - [3] malloc
	if (size + META_DATA_SIZE <= DYN_ALLOC_MAX_BLOCK_SIZE)
			return alloc_block(size);
		if (size + META_DATA_SIZE <= DYN_ALLOC_MAX_BLOCK_SIZE)
			return alloc_block(size);

		uint32 numbofpages = ROUNDUP(size, PAGE_SIZE) / PAGE_SIZE;
		uint32 index = how_to_fit(numbofpages);

		if (index != 0xFFFFFFFF){
				uint32 total = uh_length(userheap_pages[index]);
				userheap_pages[index] = uh_make(uh_allocate, numbofpages);
				userheap_pages[index + numbofpages - 1] = uh_make(uh_allocate, numbofpages);
				if (total > numbofpages){
					userheap_pages[index + numbofpages] = uh_make(uh_free, total - numbofpages);
					userheap_pages[index + total - 1] = uh_make(uh_free, total - numbofpages);
				}
			}else{
			if (numbofpages > (USER_HEAP_MAX - uheapPageAllocBreak) / PAGE_SIZE)
				return NULL;

			index = userheap_index(uheapPageAllocBreak);
			userheap_pages[index] = uh_make(uh_allocate, numbofpages);
			userheap_pages[index + numbofpages - 1] = uh_make(uh_allocate, numbofpages);
			uheapPageAllocBreak += numbofpages * PAGE_SIZE;
		}

		uint32 virtualadd = userheap_add(index);
		sys_allocate_user_mem(virtualadd, numbofpages * PAGE_SIZE);
		return (void*)virtualadd;
	//Comment the following line
    //panic("malloc() is not implemented yet...!!");
}

//=================================
// [4] FREE SPACE FROM USER HEAP:
//=================================
void free(void* virtual_address)
{
	//TODO: [PROJECT'26.IM#2] USER HEAP - [5] free
	uint32 address = (uint32)virtual_address;

			if (address < USER_HEAP_START || address >= uheapPageAllocBreak)
				panic("invalid address");

			uint32 index = userheap_index(ROUNDDOWN(address, PAGE_SIZE));
			uint32 type = uh_type(userheap_pages[index]);

			if (type == uh_buddy){
				free_block(virtual_address);
				return;
			}

			if (type != uh_allocate || address != ROUNDDOWN(address, PAGE_SIZE))
				panic("invalid address");

			uint32 pages = uh_length(userheap_pages[index]);
			uint32 total = userheap_index(uheapPageAllocBreak);
			uint32 start = index;
			uint32 length = pages;

			sys_free_user_mem(address, pages * PAGE_SIZE);
			userheap_pages[index] = 0;

			if (index > 0 && uh_type(userheap_pages[index - 1]) == uh_free){
				uint32 prev = uh_length(userheap_pages[index - 1]);
				start = index - prev;
				length += prev;
			}
			if (index + pages < total && uh_type(userheap_pages[index + pages]) == uh_free){
				length += uh_length(userheap_pages[index + pages]);
			}

			if (start + length == total){
				uheapPageAllocBreak = userheap_add(start);
			}
			else{
				userheap_pages[start] = uh_make(uh_free, length);
				userheap_pages[start + length - 1] = uh_make(uh_free, length);
			}

//Comment the following line
//	panic("free() is not implemented yet...!!");
}

//=================================
// [5] ALLOCATE SHARED VARIABLE:
//=================================
void* smalloc(char *sharedVarName, uint32 size, uint8 isWritable)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	if (size == 0) return NULL ;
	//==============================================================

	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [3] smalloc
	//Your code is here
	//Comment the following line
	panic("smalloc() is not implemented yet...!!");
}

//========================================
// [6] SHARE ON ALLOCATED SHARED VARIABLE:
//========================================
void* sget(int32 ownerEnvID, char *sharedVarName)
{
	//==============================================================
	//DON'T CHANGE THIS CODE========================================
	uheap_init();
	//==============================================================

	//TODO: [PROJECT'26.IM#6] SHARED MEMORY - [5] sget
	//Your code is here
	//Comment the following line
	panic("sget() is not implemented yet...!!");
}


//==================================================================================//
//============================== BONUS FUNCTIONS ===================================//
//==================================================================================//
//=================================
// FREE SHARED VARIABLE:
//=================================
void sfree(void* virtual_address)
{
	//TODO: [PROJECT'26.BONUS#4] EXIT #2 - [3] Free Shared Variables (sfree)
	//Your code is here
	//Comment the following line
	panic("sfree() is not implemented yet...!!");
}
