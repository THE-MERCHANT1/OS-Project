/*
 * ipc.c
 *
 *  Created on: Sep 28, 2026
 *      Author: HP
 */

#include <kern/ipc/ipc.h>
#include <inc/error.h>
#include <kern/mem/kheap.h>
#include <kern/proc/user_environment.h>
#include <kern/cpu/cpu.h>
#include <kern/conc/kspinlock.h>
#include <kern/cpu/sched.h>
#include <kern/conc/channel.h>

//==================================================================================//
//============================== GIVEN FUNCTIONS ===================================//
//==================================================================================//
/******************************************************************************/
//TODO: [PROJECT'26.IM#5] IPC#2 - [0] GIVEN FUNCTIONS
//=============================
// [1] Allocate MailboxHandle:
//=============================
//Allocate MailboxHandle object from the local storage of the given env
//Return:
//	a) if found: new MailboxHandle object
//	b) else: NULL
struct MailboxHandle* allocate_mailbox_handle(struct Env* e)
{
	struct MailboxHandle* handle = LIST_FIRST(&(e->__fmbhl__));
	if (handle == NULL) return NULL;
	LIST_REMOVE(&(e->__fmbhl__), handle);
	return handle;
}
//===========================
// [2] Free MailboxHandle:
//===========================
//Free MailboxHandle object by adding it to the local storage of the given env
void free_mailbox_handle(struct Env* e, struct MailboxHandle* mailboxHandle)
{
	if (mailboxHandle == NULL) return ;
	memset(mailboxHandle, 0, sizeof(struct MailboxHandle));
	LIST_INSERT_HEAD(&(e->__fmbhl__), mailboxHandle);
}
/******************************************************************************/

//=====================================================================================//
//============================== REQUIRED FUNCTIONS ===================================//
//=====================================================================================//

/**********************/
/*Kernel IPC Functions*/
/**********************/
int ipc_create_env_mailbox(struct Env *e, uint32 mailboxSize)
{
//TODO: [PROJECT'26.IM#4] IPC#1 - [2] ipc_create_env_mailbox
		//Your code is here
	struct Mailbox *fm = kmalloc(sizeof(struct Mailbox));
	if (fm == NULL)
		return E_NO_MEM;
	memset(fm, 0, sizeof(struct Mailbox));
	fm->ownerID = e->env_id;
	fm->msgsCnt = 0;
	fm->msgsMaxCnt = mailboxSize;
	LIST_INIT(&fm->messages);
	init_channel(&fm->blockedSenders, "koo make  block senders");
	init_channel(&fm->blockedReceivers, "koo make block receivers");
	init_kspinlock(&fm->lk, "this mailbox lock");
	e->myMailBox = fm;
	return 0;
}
int ipc_delete_env_mailbox(struct Env *e)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [3] ipc_delete_env_mailbox
		//Your code is here
		if (e == NULL || e->myMailBox == NULL)
			return 0;

		struct Mailbox *fr = e->myMailBox;

		acquire_kspinlock(&fr->lk);
		struct Message *msg;
		while ((msg = LIST_FIRST(&fr->messages)) != NULL)
		{
			LIST_REMOVE(&fr->messages, msg);
			kfree(msg);
		}
		fr->msgsCnt = 0;
		struct Env *sender;
		LIST_FOREACH(sender, &(fr->blockedSenders.queue), Env)
		{
			struct Mailbox *smb = sender->myMailBox;
			if (smb == NULL)
				continue;

			struct Message *inv = kmalloc(sizeof(struct Message));
			if (inv == NULL)
				continue;
			memset(inv, 0, sizeof(struct Message));
			inv->type = MSG_SEND_INV_MB;
			inv->senderID = e->env_id;
			inv->receiverID = sender->env_id;

			acquire_kspinlock(&smb->lk);
			LIST_INSERT_TAIL(&smb->messages, inv);
			smb->msgsCnt++;
			release_kspinlock(&smb->lk);
		}
		wakeup_all(&fr->blockedSenders);
		memset(fr->name, 0, NAMELEN);
		fr->ownerID = 0;
		fr->msgsMaxCnt = 0;
		memset(fr->senders, 0, sizeof(fr->senders));
		memset(fr->receivers, 0, sizeof(fr->receivers));

		release_kspinlock(&fr->lk);
		e->myMailBox = NULL;
		kfree(fr);

		return 0;
}
int ipc_get_mailbox(uint32 mailboxHandle, struct Mailbox **mb, uint8 connectType)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [5] ipc_get_mailbox
	//Your code is here
	//Comment the following line
	panic("ipc_get_mailbox() is not implemented yet...!!");

	/* Get a pointer to the mailbox object using the info from the given handle
	 * "mb" is a return param (passed by reference)
	 */
}

/*************************/
/*Kernel IPC System Calls*/
/*************************/
int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
//TODO: [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_send
		//Your code is here
		if (msg == NULL || msg->length > MSG_MAX_SIZE)
			return E_MB_INV_REQUEST;

		struct Env *cc = get_cpu_proc();

		//Get the mailbox
		if (destMailboxHandle != 0)
		{
			// TODO: IPC#2 (public mailbox via ipc_get_mailbox)
			return E_MB_NOT_EXIST;
		}
		struct Env *le = NULL;
		if (envid2env(msg->receiverID, &le, 0) < 0 || le == NULL)
			return E_MB_NOT_EXIST;
		struct Mailbox *fmm = le->myMailBox;
		if (fmm == NULL)
			return E_MB_NOT_EXIST;
		acquire_kspinlock(&fmm->lk);
		while (fmm->msgsCnt >= fmm->msgsMaxCnt)
		{
			sleep(&fmm->blockedSenders, &fmm->lk); 
		}
		struct Message *nm = kmalloc(sizeof(struct Message));
		if (nm == NULL)
		{
			release_kspinlock(&fmm->lk);
			return E_NO_MEM;
		}
		memset(nm, 0, sizeof(struct Message));
		nm->senderID   = cc->env_id;
		nm->receiverID = msg->receiverID;
		nm->type       = msg->type;
		nm->length     = msg->length;
		memcpy(nm->data, msg->data, msg->length);
		LIST_INSERT_TAIL(&fmm->messages, nm);
		fmm->msgsCnt++;
		wakeup_one(&fmm->blockedReceivers);
		release_kspinlock(&fmm->lk);
		return 0;
}
int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{	//TODO: [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_receive
	//Your code is here
	if (msg == NULL)
		return E_MB_INV_REQUEST;
	struct Env *cc = get_cpu_proc();
	// Get the mailbox
	if (srcMailboxHandle != 0)
	{
		// TODO: IPC#2 (public mailbox via ipc_get_mailbox)
		return E_MB_NOT_EXIST;
	}
	struct Mailbox *fmm = cc->myMailBox;
	if (fmm == NULL)
		return E_MB_NOT_EXIST;
	acquire_kspinlock(&fmm->lk);
	while (fmm->msgsCnt == 0)
	{
		sleep(&fmm->blockedReceivers, &fmm->lk);
	}
	struct Message *nm = LIST_FIRST(&fmm->messages);
	LIST_REMOVE(&fmm->messages, nm);
	fmm->msgsCnt--;
	if (fmm->msgsCnt == 0)
		wakeup_all(&fmm->blockedSenders);
	else
		wakeup_one(&fmm->blockedSenders);
	msg->senderID   = nm->senderID;
	msg->receiverID = nm->receiverID;
	msg->type       = nm->type;
	msg->length     = nm->length;
	memcpy(msg->data, nm->data, nm->length);
	kfree(nm);
	release_kspinlock(&fmm->lk);
	return 0;
}
int sys_ipc_create_mailbox(char *mailboxName)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [1] sys_ipc_create_mailbox
	//Your code is here
	//Comment the following line
	panic("sys_ipc_create_mailbox() is not implemented yet...!!");
}

int sys_ipc_delete_mailbox(uint32 mailboxHandle)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [2] sys_ipc_delete_mailbox
	//Your code is here
	//Comment the following line
	panic("sys_ipc_delete_mailbox() is not implemented yet...!!");
}

int sys_ipc_connect(uint32 ownerID, char *mailboxName, uint8 connectType)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [3] sys_ipc_connect
	//Your code is here
	//Comment the following line
	panic("sys_ipc_connect() is not implemented yet...!!");
}

int sys_ipc_disconnect(uint32 mailboxHandle)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [4] sys_ipc_disconnect
	//Your code is here
	//Comment the following line
	panic("sys_ipc_disconnect() is not implemented yet...!!");
}

int sys_ipc_broadcast(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#5] IPC#2 - [7] sys_ipc_broadcast
	//Your code is here
	//Comment the following line
	panic("sys_ipc_broadcast() is not implemented yet...!!");
}
