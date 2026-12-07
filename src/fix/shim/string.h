/* cabeçalho mínimo para o minimp3 no patcher sem runtime C (funções em nocturnefix.c) */
#pragma once
typedef unsigned int size_t;
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
void *memmove(void *, const void *, size_t);
int memcmp(const void *, const void *, size_t);
