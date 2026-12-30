// sjis.c -- text conversion between ASCII and Shift JIS
//
// Every name here is invented.

#include "common.h"
#include "sjis.h"

#define FIRST_CHAR          ' '
#define LAST_CHAR           127         // DEL, which has no counterpart

// Full-width counterpart of each ASCII character; zero ends the table
static u16 g_sjisChars[] = {
    0x8140, 0x8149, 0x8168, 0x8194, 0x8190, 0x8193, 0x8195, 0x8166,     //   ! " # $ % & '
    0x8169, 0x816A, 0x8196, 0x817B, 0x8143, 0x817C, 0x8144, 0x815E,     // ( ) * + , - . /
    0x824F, 0x8250, 0x8251, 0x8252, 0x8253, 0x8254, 0x8255, 0x8256,     // 0 1 2 3 4 5 6 7
    0x8257, 0x8258, 0x8146, 0x8147, 0x8171, 0x8181, 0x8172, 0x8148,     // 8 9 : ; < = > ?
    0x8197, 0x8260, 0x8261, 0x8262, 0x8263, 0x8264, 0x8265, 0x8266,     // @ A B C D E F G
    0x8267, 0x8268, 0x8269, 0x826A, 0x826B, 0x826C, 0x826D, 0x826E,     // H I J K L M N O
    0x826F, 0x8270, 0x8271, 0x8272, 0x8273, 0x8274, 0x8275, 0x8276,     // P Q R S T U V W
    0x8277, 0x8278, 0x8279, 0x816D, 0x818F, 0x816E, 0x814F, 0x8151,     // X Y Z [ \ ] ^ _
    0x8165, 0x8281, 0x8282, 0x8283, 0x8284, 0x8285, 0x8286, 0x8287,     // ` a b c d e f g
    0x8288, 0x8289, 0x828A, 0x828B, 0x828C, 0x828D, 0x828E, 0x828F,     // h i j k l m n o
    0x8290, 0x8291, 0x8292, 0x8293, 0x8294, 0x8295, 0x8296, 0x8297,     // p q r s t u v w
    0x8298, 0x8299, 0x829A, 0x816F, 0x8162, 0x8170, 0x8150, 0x0000      // x y z { | } ~
};

static char Sjis_CharToAscii(u16 code);
static u16  Sjis_CharFromAscii(u8 c);

// Puts the lead byte of a code first in memory
#define SWAP_BYTES(code)    ((((code) & 0xFF) << 8) | (((code) & 0xFF00) >> 8))

/* Converts text to ASCII. Single bytes are copied, and what the table lacks becomes '?'. Nothing calls it. */
void Sjis_ToAscii(const u16 *sjis, char *ascii, int size) {
    const u8 *bytes = (const u8 *)sjis;
    u8 c;
    int space = size;
    u16 code;

    do {
        if (space-- > 1) {
            c = *bytes;
        } else {
            c = 0;
        }
        if (c > 0x80) {
            code = (c << 8) | bytes[1];
            *ascii++ = Sjis_CharToAscii(code);
            bytes += 2;
        } else {
            *ascii++ = c;
            bytes++;
        }
    } while (c);

    if (space > 0) {
        *ascii = '\0';
    }
}

/* Converts text to Shift JIS and fills the rest of the field with spaces. Nothing calls it. */
void Sjis_FromAsciiPadded(const char *ascii, u16 *sjis, int length) {
    int numLeft = length;                   // characters that still fit in the field
    u16 code;

    while (*ascii && numLeft) {
        code = Sjis_CharFromAscii(*ascii++);
        code = SWAP_BYTES(code);
        *sjis++ = code;
        numLeft--;
    }

    code = Sjis_CharFromAscii(' ');
    code = SWAP_BYTES(code);
    while (numLeft) {
        *sjis++ = code;
        numLeft--;
    }
}

/* Converts text to Shift JIS. */
void Sjis_FromAscii(const char *ascii, u16 *sjis, int length) {
    int numLeft = length;
    u16 code;

    while (*ascii && numLeft) {
        code = Sjis_CharFromAscii(*ascii++);
        code = SWAP_BYTES(code);
        *sjis++ = code;
        numLeft--;
    }
    if (numLeft > 0) {
        *sjis = 0;
    }
}

/* Looks a Shift JIS code up; returns '?' if it is not in the table. */
static char Sjis_CharToAscii(u16 code) {
    const u16 *entry = g_sjisChars;
    char c = FIRST_CHAR;

    while (*entry) {
        if (*entry++ == code) {
            return c;
        }
        c++;
    }
    return '?';
}

/* Returns the Shift JIS code of an ASCII character, or zero. */
static u16 Sjis_CharFromAscii(u8 c) {
    if (c >= FIRST_CHAR && c <= LAST_CHAR) {
        return g_sjisChars[c - FIRST_CHAR];
    }
    return 0;
}
