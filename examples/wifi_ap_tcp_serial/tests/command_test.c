#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include "../src/command.h"

static void check(command_parser_t *parser, const uint8_t *input, size_t length,
                  const command_result_t *expected) {
    for (size_t i = 0; i < length; i++) {
        assert(command_feed(parser, input[i]) == expected[i]);
    }
}

int main(void) {
    command_parser_t usb = {0};
    command_parser_t ble = {0};

    check(&usb, (const uint8_t *)"O", 1, (command_result_t[]){COMMAND_NONE});
    check(&ble, (const uint8_t *)"OFF\r\nON\n", 8,
          (command_result_t[]){COMMAND_NONE, COMMAND_NONE, COMMAND_NONE, COMMAND_OFF,
                               COMMAND_NONE, COMMAND_NONE, COMMAND_NONE, COMMAND_ON});
    check(&usb, (const uint8_t *)"N\n", 2, (command_result_t[]){COMMAND_NONE, COMMAND_ON});
    check(&usb, (const uint8_t *)"ONX\nON \rON\n", 11,
          (command_result_t[]){COMMAND_NONE, COMMAND_NONE, COMMAND_NONE, COMMAND_INVALID,
                               COMMAND_NONE, COMMAND_NONE, COMMAND_NONE, COMMAND_INVALID,
                               COMMAND_NONE, COMMAND_NONE, COMMAND_ON});
    check(&ble, (const uint8_t *)"OFFF\nOFF\n", 9,
          (command_result_t[]){COMMAND_NONE, COMMAND_NONE, COMMAND_NONE, COMMAND_NONE,
                               COMMAND_INVALID, COMMAND_NONE, COMMAND_NONE, COMMAND_NONE,
                               COMMAND_OFF});
    check(&ble, (const uint8_t[]){'O', 'N', 0, '\n'}, 4,
          (command_result_t[]){COMMAND_NONE, COMMAND_NONE, COMMAND_NONE, COMMAND_INVALID});
    return 0;
}
