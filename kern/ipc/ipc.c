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
	struct Mailbox *mb = kmalloc(sizeof(struct Mailbox));
		if (mb == NULL)
			return E_NO_MEM;
		memset(mb, 0, sizeof(struct Mailbox));
		mb->ownerID = e->env_id;
		mb->msgsCnt = 0;
		mb->msgsMaxCnt = mailboxSize;
		LIST_INIT(&mb->messages);
		init_channel(&mb->blockedSenders, "mb blocked senders");
		init_channel(&mb->blockedReceivers, "mb blocked receivers");
		init_kspinlock(&mb->lk, "mailbox lock");

		e->myMailBox = mb;
		//Note: this function already called in initialize_environment(...)
		return 0;
	//Comment the following line
	//warn("Not Implemented Yet!");

	//Note: this function already called in initialize_environment(...)
	return 0;
}
int ipc_delete_env_mailbox(struct Env *e)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [3] ipc_delete_env_mailbox
	//Your code is here
	if (e == NULL || e->myMailBox == NULL)
				return 0;

			struct Mailbox *mb = e->myMailBox;

			acquire_kspinlock(&mb->lk);
			struct Message *msg;
			while ((msg = LIST_FIRST(&mb->messages)) != NULL)
			{
				LIST_REMOVE(&mb->messages, msg);
				kfree(msg);
			}
			mb->msgsCnt = 0;

			struct Env *sender;
			LIST_FOREACH(sender, &(mb->blockedSenders.queue), Env)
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
			wakeup_all(&mb->blockedSenders);
			memset(mb->name, 0, NAMELEN);
			mb->ownerID = 0;
			mb->msgsMaxCnt = 0;
			memset(mb->senders, 0, sizeof(mb->senders));
			memset(mb->receivers, 0, sizeof(mb->receivers));
			release_kspinlock(&mb->lk);
			e->myMailBox = NULL;
			kfree(mb);

			return 0;
	//Comment the following line
	//panic("ipc_delete_env_mailbox() is not implemented yet...!!");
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
	//TODO: [PROJECT'26.IM#4] IPC#1 - [5] sys_ipc_send
	//Your code is here
	if (msg == NULL || msg->length > MSG_MAX_SIZE)
				return E_MB_INV_REQUEST;

			struct Env *cur = get_cpu_proc();
			if (destMailboxHandle != 0)
			{
				// TODO: IPC#2 (public mailbox via ipc_get_mailbox) - not implemented in this project
				return E_MB_NOT_EXIST;
			}
			struct Env *dest = NULL;
			if (envid2env(msg->receiverID, &dest, 0) < 0 || dest == NULL)
				return E_MB_NOT_EXIST;

			struct Mailbox *mb = dest->myMailBox;
			if (mb == NULL)
				return E_MB_NOT_EXIST;

			acquire_kspinlock(&mb->lk);
			while (mb->msgsCnt >= mb->msgsMaxCnt)
			{
				sleep(&mb->blockedSenders, &mb->lk);   // releases mb->lk, re-acquires on wake-up
			}
			struct Message *nm = kmalloc(sizeof(struct Message));
			if (nm == NULL)
			{
				release_kspinlock(&mb->lk);
				return E_NO_MEM;
			}
			memset(nm, 0, sizeof(struct Message));
			nm->senderID   = cur->env_id;        // set by kernel (can't be forged)
			nm->receiverID = msg->receiverID;
			nm->type       = msg->type;          // take care of the message type
			nm->length     = msg->length;
			memcpy(nm->data, msg->data, msg->length);
			LIST_INSERT_TAIL(&mb->messages, nm);
			mb->msgsCnt++;

			wakeup_one(&mb->blockedReceivers);

			release_kspinlock(&mb->lk);
			return 0;

	//Comment the following line
	//panic("sys_ipc_send() is not implemented yet...!!");

}
int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_receive
	//Your code is here
	if (msg == NULL)
			return E_MB_INV_REQUEST;

		struct Env *cur = get_cpu_proc();
		if (srcMailboxHandle != 0)
		{
			// TODO: IPC#2 (public mailbox via ipc_get_mailbox) - not implemented in this project
			return E_MB_NOT_EXIST;
		}

		struct Mailbox *mb = cur->myMailBox;
		if (mb == NULL)
			return E_MB_NOT_EXIST;

		acquire_kspinlock(&mb->lk);
		while (mb->msgsCnt == 0)
		{
			sleep(&mb->blockedReceivers, &mb->lk);
		}
		struct Message *nm = LIST_FIRST(&mb->messages);
		LIST_REMOVE(&mb->messages, nm);
		mb->msgsCnt--;
		if (mb->msgsCnt == 0)
			wakeup_all(&mb->blockedSenders);
		else
			wakeup_one(&mb->blockedSenders);
		msg->senderID   = nm->senderID;
		msg->receiverID = nm->receiverID;
		msg->type       = nm->type;          // take care of the message type
		msg->length     = nm->length;
		memcpy(msg->data, nm->data, nm->length);

		kfree(nm);

		release_kspinlock(&mb->lk);
		return 0;
	//Comment the following line
	//panic("sys_ipc_receive() is not implemented yet...!!");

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
