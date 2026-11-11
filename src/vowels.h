#ifndef VOWELS_H
#define VOWELS_H

#include <windows.h>

/* Удаляет из строки UTF-8 все гласные (латинские aeiou и русские, любой регистр).
   Результат пишется в out (выделяется HeapAlloc), длина - в *out_len.
   0 - успех, -1 - ошибка (нет памяти / слишком длинная строка). */
int remove_vowels(const char *in, DWORD in_len, char **out, DWORD *out_len);

#endif
