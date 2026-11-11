/* Родительский процесс (вариант 18) на отображаемой памяти.
   Первые две строки - имена файлов для child1 и child2 (родитель открывает их и отдаёт детям
   как stdout). Дальше нечётные строки идут child1, чётные - child2 через общую память:
   у каждого ребёнка своя ячейка и два события - req ("данные лежат") и free ("ячейка свободна"). */
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "common.h"
#include "shm.h"

typedef struct {
    HANDLE req, free_ev;
    PROCESS_INFORMATION pi;
} Child;

static Shared *shm;
static Child ch[2];

static int child_path(WCHAR *buf, DWORD size)
{
    DWORD n = GetModuleFileNameW(NULL, buf, size);
    if (n == 0 || n >= size) {
        print_last_error("GetModuleFileName");
        return -1;
    }
    WCHAR *slash = wcsrchr(buf, L'\\');
    size_t dir_len = slash ? (size_t)(slash - buf + 1) : 0;
    if (dir_len + 10 > size) {
        warn("error: path to child.exe is too long\n");
        return -1;
    }
    wcscpy(buf + dir_len, L"child.exe");
    return 0;
}

static HANDLE open_result_file(const char *name)
{
    WCHAR wname[MAX_PATH];
    if (MultiByteToWideChar(CP_UTF8, 0, name, -1, wname, MAX_PATH) == 0) {
        print_last_error("MultiByteToWideChar(file name)");
        return INVALID_HANDLE_VALUE;
    }
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };   /* станет stdout ребёнка */
    HANDLE f = CreateFileW(wname, GENERIC_WRITE, FILE_SHARE_READ, &sa,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        print_last_error("CreateFile(result file)");
    return f;
}

/* Ждём, пока ячейка k освободится. -1, если ребёнок завершился. */
static int wait_free(int k)
{
    HANDLE wait[2] = { ch[k].free_ev, ch[k].pi.hProcess };
    DWORD w = WaitForMultipleObjects(2, wait, FALSE, INFINITE);
    if (w == WAIT_OBJECT_0)
        return 0;
    if (w == WAIT_OBJECT_0 + 1)
        warn("error: child%d terminated unexpectedly\n", k + 1);
    else
        print_last_error("WaitForMultipleObjects");
    return -1;
}

/* Отправить строку ребёнку k. Длинную строку режем на куски по границе символа UTF-8. */
static int send_line(int k, const char *line, DWORD len)
{
    Slot *slot = &shm->slot[k];
    DWORD off = 0;
    do {
        DWORD part = len - off;
        if (part > SLOT_DATA - 1) {
            part = SLOT_DATA - 1;
            while (part > 0 && ((unsigned char)line[off + part] & 0xC0) == 0x80)
                part--;                          /* не разрезать русскую букву */
        }
        if (wait_free(k) != 0)
            return -1;
        memcpy(slot->data, line + off, part);
        slot->data[part] = '\0';
        slot->length = (LONG)part;
        off += part;
        slot->last = (off == len);
        slot->command = CMD_DATA;
        if (!SetEvent(ch[k].req)) {
            print_last_error("SetEvent(req)");
            return -1;
        }
    } while (off < len);
    return 0;
}

int main(void)
{
    DWORD pid = GetCurrentProcessId();
    HANDLE map = NULL, self = NULL;
    LineReader user;
    int ret = 1, rc;

    say("[parent PID=%lu TID=%lu]\n", pid, GetCurrentThreadId());

    /* отображение без файла на диске (в файле подкачки); дескрипторы наследуемые */
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    map = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, SHM_SIZE, NULL);
    if (map == NULL) {
        print_last_error("CreateFileMapping");
        goto cleanup;
    }
    shm = MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, SHM_SIZE);
    if (shm == NULL) {
        print_last_error("MapViewOfFile");
        goto cleanup;
    }
    for (int k = 0; k < 2; k++) {
        ch[k].req = CreateEventW(&sa, FALSE, FALSE, NULL);      /* автосброс, не взведено */
        ch[k].free_ev = CreateEventW(&sa, FALSE, TRUE, NULL);   /* ячейка сначала свободна */
        if (ch[k].req == NULL || ch[k].free_ev == NULL) {
            print_last_error("CreateEvent");
            goto cleanup;
        }
    }
    /* дескриптор своего процесса для детей, чтобы они видели завершение родителя */
    HANDLE me = GetCurrentProcess();
    if (!DuplicateHandle(me, me, me, &self, SYNCHRONIZE, TRUE, 0)) {
        print_last_error("DuplicateHandle");
        goto cleanup;
    }

    lr_init(&user, GetStdHandle(STD_INPUT_HANDLE));
    for (int k = 0; k < 2; k++) {
        char *name;
        DWORD len;
        say("File name for child%d: ", k + 1);
        rc = lr_getline(&user, &name, &len);
        if (rc != 1 || len == 0) {
            if (rc == -1)
                print_last_error("ReadFile(stdin)");
            else
                warn("error: file name is empty\n");
            if (rc == 1)
                HeapFree(GetProcessHeap(), 0, name);
            goto cleanup;
        }
        HANDLE file = open_result_file(name);
        HeapFree(GetProcessHeap(), 0, name);
        if (file == INVALID_HANDLE_VALUE)
            goto cleanup;

        WCHAR exe[MAX_PATH], cmdline[MAX_PATH + 100];
        if (child_path(exe, MAX_PATH) != 0) {
            CloseHandle(file);
            goto cleanup;
        }
        swprintf(cmdline, MAX_PATH + 100, L"\"%ls\" %d %llu %llu %llu %llu", exe, k + 1,
                 (unsigned long long)(ULONG_PTR)map, (unsigned long long)(ULONG_PTR)ch[k].req,
                 (unsigned long long)(ULONG_PTR)ch[k].free_ev, (unsigned long long)(ULONG_PTR)self);

        STARTUPINFOW si = {0};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = NULL;                     /* stdin ребёнку не нужен */
        si.hStdOutput = file;                    /* stdout ребёнка -> файл */
        si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        BOOL ok = CreateProcessW(exe, cmdline, NULL, NULL, TRUE, 0, NULL, NULL, &si, &ch[k].pi);
        if (!ok)
            print_last_error("CreateProcess(child.exe)");
        CloseHandle(file);                       /* файл теперь открыт у ребёнка */
        if (!ok)
            goto cleanup;
        say("[parent PID=%lu] created child%d PID=%lu, mapping at %p\n",
            pid, k + 1, ch[k].pi.dwProcessId, (void *)shm);
    }

    say("Enter lines (Ctrl+Z, Enter - finish):\n");
    ret = 0;
    for (int n = 1;; n++) {
        char *line;
        DWORD len;
        rc = lr_getline(&user, &line, &len);
        if (rc == 1 && line[0] == '\x1A') {      /* Ctrl+Z в консоли - конец ввода */
            HeapFree(GetProcessHeap(), 0, line);
            rc = 0;
        }
        if (rc == 0)
            break;
        if (rc == -1) {
            print_last_error("ReadFile(stdin)");
            ret = 1;
            break;
        }
        int k = (n % 2 == 1) ? 0 : 1;            /* нечётные -> child1, чётные -> child2 */
        int err = send_line(k, line, len);
        HeapFree(GetProcessHeap(), 0, line);
        if (err != 0) {
            ret = 1;
            break;
        }
        say("[parent PID=%lu] line %d -> child%d\n", pid, n, k + 1);
    }

cleanup:
    /* говорим детям, что строк больше не будет (при ошибке тоже) */
    for (int k = 0; k < 2; k++) {
        if (ch[k].pi.hProcess == NULL || wait_free(k) != 0)
            continue;
        shm->slot[k].command = CMD_EXIT;
        if (!SetEvent(ch[k].req)) {
            print_last_error("SetEvent(req)");
            ret = 1;
        }
    }

    for (int k = 0; k < 2; k++) {
        if (ch[k].pi.hProcess == NULL)
            continue;
        DWORD code = 0;
        if (WaitForSingleObject(ch[k].pi.hProcess, INFINITE) == WAIT_FAILED) {
            print_last_error("WaitForSingleObject");
            ret = 1;
        } else if (!GetExitCodeProcess(ch[k].pi.hProcess, &code)) {
            print_last_error("GetExitCodeProcess");
            ret = 1;
        } else {
            say("[parent PID=%lu] child%d exited with code %lu\n", pid, k + 1, code);
            if (code != 0)
                ret = 1;
        }
        CloseHandle(ch[k].pi.hThread);
        CloseHandle(ch[k].pi.hProcess);
    }
    if (shm && !UnmapViewOfFile(shm)) {
        print_last_error("UnmapViewOfFile");
        ret = 1;
    }
    for (int k = 0; k < 2; k++) {
        if (ch[k].req)     CloseHandle(ch[k].req);
        if (ch[k].free_ev) CloseHandle(ch[k].free_ev);
    }
    if (self) CloseHandle(self);
    if (map)  CloseHandle(map);
    return ret;
}
