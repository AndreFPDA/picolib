#ifndef COMMAND_H
#define COMMAND_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t bytes[3];
    unsigned length;
    bool overflow;
} command_parser_t;

typedef enum {
    COMMAND_NONE,
    COMMAND_ON,
    COMMAND_OFF,
    COMMAND_INVALID
} command_result_t;

command_result_t command_feed(command_parser_t *parser, uint8_t byte);

#endif
