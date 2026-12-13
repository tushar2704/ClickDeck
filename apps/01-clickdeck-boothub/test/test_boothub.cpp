#include <cassert>
#include <cstdio>
#include <cstring>

#include "boothub_logic.h"

using namespace clickdeck::boothub;

int main() {
    // 1. ESP32-S3 Image header checks
    uint8_t validHdr[24]{};
    validHdr[0] = 0xE9;
    validHdr[1] = 4;        // 4 segments
    validHdr[4] = 0x00;
    validHdr[5] = 0x10;
    validHdr[6] = 0x00;
    validHdr[7] = 0x42;     // entry 0x42001000
    validHdr[12] = 0x09;
    validHdr[13] = 0x00;    // ESP32-S3 chip id = 0x0009

    auto ok = validateEsp32S3ImageHeader(validHdr, sizeof(validHdr), 512000, 3276800);
    assert(ok.valid);
    assert(ok.segment_count == 4);
    assert(ok.chip_id == 0x0009);
    assert(ok.entry_addr == 0x42001000);

    uint8_t badMagic[24]{};
    memcpy(badMagic, validHdr, 24);
    badMagic[0] = 0xAA;
    assert(!validateEsp32S3ImageHeader(badMagic, 24, 512000, 3276800).valid);

    uint8_t wrongChip[24]{};
    memcpy(wrongChip, validHdr, 24);
    wrongChip[12] = 0x00;  // ESP32 original
    assert(!validateEsp32S3ImageHeader(wrongChip, 24, 512000, 3276800).valid);

    assert(!validateEsp32S3ImageHeader(validHdr, 24, 4000000, 3276800).valid);

    // 2. Path sanitization checks (traversal protection)
    char path[64]{};
    assert(sanitizeSdAppPath("../../etc/passwd", path, sizeof(path)));
    assert(std::strcmp(path, "/apps/passwd.bin") == 0);

    assert(sanitizeSdAppPath("SlateOS v1.bin", path, sizeof(path)));
    assert(std::strcmp(path, "/apps/SlateOS_v1.bin") == 0);

    assert(!sanitizeSdAppPath("..", path, sizeof(path)));
    assert(!sanitizeSdAppPath(".hidden", path, sizeof(path)));
    assert(!sanitizeSdAppPath("", path, sizeof(path)));

    // 3. SHA-256 hex digest comparison
    uint8_t digest[32]{};
    digest[0] = 0xAB;
    digest[1] = 0xCD;
    digest[31] = 0xEF;
    const char* hexOk = "abcd0000000000000000000000000000000000000000000000000000000000ef";
    const char* hexBad = "abcd0000000000000000000000000000000000000000000000000000000000ee";
    assert(hexDigestEqual(digest, hexOk));
    assert(!hexDigestEqual(digest, hexBad));
    assert(!hexDigestEqual(digest, "short"));

    // 4. JSON OTA catalog parsing
    const char* catalog = R"({
      "apps": [
        {
          "name": "SlateOS",
          "ver": "1.2.0",
          "url": "https://example.com/slateos.bin",
          "sha256": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
          "size": 1048576
        },
        {
          "name": "PixelBlade",
          "ver": "1.0.1",
          "url": "https://example.com/pixelblade.bin",
          "sha256": "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210",
          "size": 655360
        },
        {
          "name": "InvalidNoSha",
          "url": "https://example.com/bad.bin"
        }
      ]
    })";
    OtaCatalogEntry entries[8]{};
    size_t count = parseOtaCatalogJson(catalog, std::strlen(catalog), entries, 8);
    assert(count == 2);
    assert(std::strcmp(entries[0].name, "SlateOS") == 0);
    assert(std::strcmp(entries[0].version, "1.2.0") == 0);
    assert(entries[0].size == 1048576);
    assert(std::strcmp(entries[1].name, "PixelBlade") == 0);

    std::printf("BootHub native tests: ALL PASSED\n");
    return 0;
}
