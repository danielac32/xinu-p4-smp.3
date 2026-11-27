/* sshAlloc.c */
#include <conf.h>
#include <interrupt.h>
#include <ssh.h>

int sshAlloc(void)
{
    irqmask im = disable();
    int i;
    for (i = 0; i < NSSH; ++i)
    {
        if (SSH_STATE_FREE == sshtab[i].state)
        {
            sshtab[i].state = SSH_STATE_ALLOC;
            restore(im);
            return i + SSH0;
        }
    }
    restore(im);
    return SYSERR;
}
