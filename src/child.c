/* Дочерний процесс: получает строки через отображаемую память (file mapping),
   удаляет гласные и пишет результат в stdout (родитель перенаправил его в файл).
   Аргументы: child.exe <1|2> <hMapping> <hReq> <hFree> <hParent>
   (значения унаследованных дескрипторов в десятичном виде). */
#include <stdlib.h>

#include "common.h"
#include "shm.h"
#include "vowels.h"

static HANDLE arg_handle(const char *s)
{
    char *end;
    unsigned long long v = strtoull(s, &end, 10);
    if (*end != '\0' || v == 0)
        return NULL;
    return (HANDLE)(ULONG_PTR)v;
}

int main(int argc, char **argv)
{
    if (argc != 6 || (argv[1][0] != '1' && argv[1][0] != '2') || argv[1][1] != '\0') {
        warn("usage: child.exe <1|2> <hMap> <hReq> <hFree> <hParent>\n");
        return 1;
    }
    int id = argv[1][0] - '0';
    HANDLE map = arg_handle(argv[2]);
    HANDLE req = arg_handle(argv[3]);
    HANDLE free_ev = arg_handle(argv[4]);
    HANDLE parent = arg_handle(argv[5]);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD pid = GetCurrentProcessId();
    if (!map || !req || !free_ev || !parent) {
        warn("error: bad handle arguments\n");
        return 1;
    }
    if (out == NULL || out == INVALID_HANDLE_VALUE) {
        print_last_error("GetStdHandle");
        return 1;
    }

    Shared *shm = MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, SHM_SIZE);
    if (shm == NULL) {
        print_last_error("MapViewOfFile");
        return 1;
    }
    Slot *slot = &shm->slot[id - 1];
    warn("[child%d PID=%lu TID=%lu] started, mapping at %p\n",
         id, pid, GetCurrentThreadId(), (void *)shm);

    int exit_code = 0, lines = 0, new_line = 1;
    for (;;) {
        /* ждём строку или завершения родителя */
        HANDLE wait[2] = { req, parent };
        DWORD w = WaitForMultipleObjects(2, wait, FALSE, INFINITE);
        if (w == WAIT_OBJECT_0 + 1) {
            warn("[child%d PID=%lu] parent process terminated\n", id, pid);
            exit_code = 1;
            break;
        }
        if (w != WAIT_OBJECT_0) {
            print_last_error("WaitForMultipleObjects");
            exit_code = 1;
            break;
        }
        if (slot->command == CMD_EXIT)
            break;

        LONG len = slot->length;
        if (slot->command != CMD_DATA || len < 0 || len >= SLOT_DATA) {
            warn("error: bad data in shared memory\n");
            exit_code = 1;
            break;
        }
        char *res;
        DWORD res_len;
        if (remove_vowels(slot->data, (DWORD)len, &res, &res_len) != 0) {
            warn("error: not enough memory\n");
            exit_code = 1;
            break;
        }
        int last = slot->last;
        if (last)
            res[res_len++] = '\n';               /* под '\n' в res есть место */
        int err = write_all(out, res, res_len);
        if (err != 0) {
            print_last_error("WriteFile(stdout)");
        } else if (new_line && last) {
            res[res_len - 1] = '\0';
            warn("[child%d PID=%lu] \"%s\" -> \"%s\"\n", id, pid, slot->data, res);
        } else {
            warn("[child%d PID=%lu] part of a long line: %ld bytes\n", id, pid, len);
        }
        HeapFree(GetProcessHeap(), 0, res);
        if (err != 0) {
            exit_code = 1;
            break;
        }
        new_line = last;
        lines += last;

        /* ячейка свободна */
        if (!SetEvent(free_ev)) {
            print_last_error("SetEvent(free)");
            exit_code = 1;
            break;
        }
    }

    if (!UnmapViewOfFile(shm)) {
        print_last_error("UnmapViewOfFile");
        exit_code = 1;
    }
    warn("[child%d PID=%lu] finished, %d lines, exit code %d\n", id, pid, lines, exit_code);
    return exit_code;
}
