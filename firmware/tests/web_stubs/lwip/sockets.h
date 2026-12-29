#pragma once
#include <stddef.h>
#define MSG_DONTWAIT 0x08
int lwip_send(int fd,const void* data,size_t length,int flags);
