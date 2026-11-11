#ifndef SHM_H
#define SHM_H

#include <windows.h>

/* Размер буфера одной ячейки. Строка длиннее передаётся несколькими кусками. */
#define SLOT_DATA  (64 * 1024)

typedef enum {
    CMD_DATA = 1,   /* в data[] лежит кусок строки */
    CMD_EXIT = 2    /* строк больше не будет */
} Command;

/* Ячейка для одного ребёнка. Доступ строго по очереди:
   родитель ждёт событие free, пишет кусок и сигналит req;
   ребёнок ждёт req, обрабатывает кусок и сигналит free. */
typedef struct {
    LONG command;
    LONG length;              /* сколько байт в data (без '\0') */
    LONG last;                /* 1 - это последний кусок строки */
    char data[SLOT_DATA];     /* кусок строки в UTF-8, кончается '\0' */
} Slot;

/* Вся отображаемая память: slot[0] - для child1, slot[1] - для child2 */
typedef struct {
    Slot slot[2];
} Shared;

#define SHM_SIZE  sizeof(Shared)

#endif
