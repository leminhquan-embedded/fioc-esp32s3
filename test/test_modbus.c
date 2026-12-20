#include <stdio.h>
#include <string.h>
#include "modbus_rtu.h"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
int main(void) {
    uint8_t req[8];
    CHECK(modbus_build_read(req, 1, 3, 0, 2) == 8);
    const uint8_t want[8] = {0x01,0x03,0x00,0x00,0x00,0x02,0xC4,0x0B};   /* khung mẫu kinh điển */
    CHECK(memcmp(req, want, 8) == 0);
    CHECK(modbus_build_read(req, 1, 6, 0, 2) == 0);     /* fn sai */
    CHECK(modbus_build_read(req, 1, 3, 0, 17) == 0);    /* qty quá lớn */

    /* phản hồi: temp = 0x00FA = 25.0, hum = 0x0190 = 40.0 */
    uint8_t rsp[9] = {0x01,0x03,0x04,0x00,0xFA,0x01,0x90,0,0};
    uint16_t crc = modbus_crc16(rsp, 7); rsp[7] = crc & 0xFF; rsp[8] = crc >> 8;
    uint16_t regs[2]; uint8_t exc = 0;
    CHECK(modbus_parse_read(rsp, 9, 1, 3, 2, regs, &exc) == MODBUS_OK);
    CHECK(regs[0] == 250 && regs[1] == 400);
    CHECK(modbus_parse_read(rsp, 9, 2, 3, 2, regs, &exc) == MODBUS_ERR_ID);
    CHECK(modbus_parse_read(rsp, 0, 1, 3, 2, regs, &exc) == MODBUS_ERR_TIMEOUT);
    CHECK(modbus_parse_read(rsp, 4, 1, 3, 2, regs, &exc) == MODBUS_ERR_SHORT);
    CHECK(modbus_parse_read(rsp, 9, 1, 3, 1, regs, &exc) == MODBUS_ERR_LENGTH);
    rsp[4] ^= 1;
    CHECK(modbus_parse_read(rsp, 9, 1, 3, 2, regs, &exc) == MODBUS_ERR_CRC);

    uint8_t ex[5] = {0x01,0x83,0x02,0,0};
    crc = modbus_crc16(ex, 3); ex[3] = crc & 0xFF; ex[4] = crc >> 8;
    CHECK(modbus_parse_read(ex, 5, 1, 3, 2, regs, &exc) == MODBUS_ERR_EXCEPTION && exc == 2);

    /* temp âm: 0xFF9C = -100 => -10.0 độ nếu ép int16_t */
    CHECK((int16_t)0xFF9C == -100);
    printf(fails ? "CO LOI\n" : "modbus_rtu: tat ca test dat\n");
    return fails;
}
