# طبعااا عشان مش لاقي فيلاتي ف حطيطها هنااااا احا بقا المهم ده الخاص ب ال kern/ipc/ipc.c
#include <kern/ipc/ipc.h>
#include <inc/error.h>
#include <kern/mem/kheap.h>
#include <kern/proc/user_environment.h>
#include <kern/cpu/cpu.h>
#include <kern/conc/kspinlock.h>
#include <kern/cpu/sched.h>
#include <kern/conc/channel.h>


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

}int sys_ipc_send(uint32 destMailboxHandle, struct Message *msg)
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


}
int sys_ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{

	////TODO: [PROJECT'26.IM#4] IPC#1 - [7] sys_ipc_receive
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

}
#هناا بقا الحته التانيه lib/ipc.c
#include <inc/syscall.h>
#include <inc/lib.h>

int ipc_create_data_message(uint8 *data, uint16 length, struct Message* msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [1] ipc_create_data_message
	//Your code is here
	//Comment the following line
	//panic("ipc_create_data_message() is not implemented yet...!!");
	if (msg==NULL)
		return E_MB_INV_MSG ;// if user but nothing don't stop
	if (data==NULL || length ==0 || length > MSG_MAX_SIZE){
		return E_MB_INV_MSG ;
	}
	msg->type=MSG_DATA;
	msg->length=length;
	memcpy(msg->data,data,length); // for but data in msg
	return 0;
	//Note: msg is a return param (passed by reference)

	return 0;
}
int ipc_send(uint32 destMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [4] ipc_send
	//Your code is here
	//Comment the following line
	//panic("ipc_send() is not implemented yet...!!");
	if (msg == NULL)
	    return E_MB_OPER_FAILED;

	if (msg->length > MSG_MAX_SIZE)
	    return E_MB_OPER_FAILED;

	if (msg->senderID != myEnv->env_id)
	    return E_MB_OPER_FAILED;

	int far = sys_ipc_send(destMailboxHandle, msg);
	if (far < 0)
		panic("sys_ipc_send can't send %d",far);
	return far;


}
int ipc_receive(uint32 srcMailboxHandle, struct Message *msg)
{
	//TODO: [PROJECT'26.IM#4] IPC#1 - [6] ipc_receive
	//Your code is here
	//Comment the following line
	//panic("ipc_receive() is not implemented yet...!!");

	if (msg==NULL)
		return E_MB_OPER_FAILED;
	if (msg->length > MSG_MAX_SIZE)
		return E_MB_OPER_FAILED;
	if (msg->receiverID != (uint32)myEnv->env_id && msg->receiverID != UINT_MAX)
	return E_MB_OPER_FAILED;
	int fr= sys_ipc_receive(srcMailboxHandle, msg);
	if (fr<0)
		panic(" failed with error %d", fr);
	return fr ;
}
