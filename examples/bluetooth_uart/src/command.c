#include "command.h"

#include <string.h>

command_result_t command_feed(command_parser_t *parser, uint8_t byte) {
    if (byte != '\r' && byte != '\n') {
        if (parser->length < sizeof(parser->bytes)) {
            parser->bytes[parser->length++] = byte;
        } else {
            parser->overflow = true;
        }
        return COMMAND_NONE;
    }

    command_result_t result = COMMAND_INVALID;
    if (!parser->overflow) {
        if (parser->length == 0) {
            result = COMMAND_NONE;
        } else if (parser->length == 2 && memcmp(parser->bytes, "ON", 2) == 0) {
            result = COMMAND_ON;
        } else if (parser->length == 3 && memcmp(parser->bytes, "OFF", 3) == 0) {
            result = COMMAND_OFF;
        }
    }
    parser->length = 0;
    parser->overflow = false;
    return result;
}
