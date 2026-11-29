/* Dolphin SDK OS library: mutexes (only the part this game links). */

#include <dolphin/os.h>
#include <dolphin/os/OSMutex.h>
#include <dolphin/os/OSThread.h>

/* Takes the first mutex off a thread's held list. */
#define PopHead(queue, mutex, link)              \
    do {                                         \
        OSMutex *__next;                         \
                                                 \
        (mutex) = (queue)->head;                 \
        __next = (mutex)->link.next;             \
        if (__next == NULL) {                    \
            (queue)->tail = NULL;                \
        } else {                                 \
            __next->link.prev = NULL;            \
        }                                        \
        (queue)->head = __next;                  \
    } while (0)

/* Releases every mutex an exiting thread still holds and wakes their waiters. */
void __OSUnlockAllMutex(OSThread *thread) {
    OSMutex *mutex;

    while (thread->queueMutex.head) {
        PopHead(&thread->queueMutex, mutex, link);
        mutex->count = 0;
        mutex->thread = NULL;
        OSWakeupThread(&mutex->queue);
    }
}
