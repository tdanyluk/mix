#ifndef MIX_H
#define MIX_H

#define TERM 19
#define TERM_BUF_CHARS 70

/* Addresses must be word-aligned. Devices 16 and 17 transfer 16 words
   (80 bytes), device 18 transfers 24 words (120 bytes), and device 19
   transfers 14 words (70 bytes). The buffer must contain at least that
   many words or bytes for the selected device. */
void in(void *address, int device);
void out(void *address, int device);

/* The word-aligned buffer must hold two words (10 bytes). */
void chr(int value, void *address);

/* Read two word-aligned words (10 bytes). Each byte contributes its value
   modulo 10; the first word supplies the sign. Overflow halts with MIX ERROR. */
int num(void *address);

#endif
