#include "vowels.h"

#include <wchar.h>

static const WCHAR VOWELS[] = L"aeiouAEIOUаеёиоуыэюяАЕЁИОУЫЭЮЯ";

int remove_vowels(const char *in, DWORD in_len, char **out, DWORD *out_len)
{
    HANDLE heap = GetProcessHeap();

    if (in_len == 0) {
        *out = HeapAlloc(heap, 0, 1);
        if (*out == NULL)
            return -1;
        *out_len = 0;
        return 0;
    }
    if (in_len > 0x7FFFFFFF / 4)
        return -1;

    /* UTF-8 -> UTF-16, чтобы русские буквы были одним символом */
    int wn = MultiByteToWideChar(CP_UTF8, 0, in, (int)in_len, NULL, 0);
    WCHAR *w = wn > 0 ? HeapAlloc(heap, 0, wn * sizeof(WCHAR)) : NULL;
    if (w == NULL)
        return -1;
    MultiByteToWideChar(CP_UTF8, 0, in, (int)in_len, w, wn);

    int k = 0;
    for (int i = 0; i < wn; i++)
        if (w[i] == 0 || wcschr(VOWELS, w[i]) == NULL)   /* wcschr находит и сам '\0' */
            w[k++] = w[i];

    /* обратно в UTF-8; один символ UTF-16 занимает не больше 3 байт */
    char *res = HeapAlloc(heap, 0, (SIZE_T)k * 3 + 1);
    if (res == NULL) {
        HeapFree(heap, 0, w);
        return -1;
    }
    int n = k ? WideCharToMultiByte(CP_UTF8, 0, w, k, res, k * 3, NULL, NULL) : 0;
    HeapFree(heap, 0, w);
    if (k && n <= 0) {
        HeapFree(heap, 0, res);
        return -1;
    }
    *out = res;
    *out_len = (DWORD)n;
    return 0;
}
