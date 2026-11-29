#ifndef GLOBAL_DESTRUCTOR_CHAIN_H
#define GLOBAL_DESTRUCTOR_CHAIN_H

typedef struct DestructorChain {
    struct DestructorChain *next;
    void (*destructor)(void *, short);
    void *object;
} DestructorChain;

extern DestructorChain *__global_destructor_chain;

#endif
