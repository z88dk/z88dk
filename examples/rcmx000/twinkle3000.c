/*
    Z88DK - Rabbit Control Module examples
    Led blinking for the Rabbit 3000

    $Id: twinkle3000.c,v 1.1 2007-02-28 11:23:15 stefano Exp $
*/


void setup_io(void)
{
#asm
    ; This could have been better documented but its possible to look it up in the ;
    ; Rabbit3000 manuals ;

    ld a,0 ;
    ioi ld (0x4e),a ;

    ld a,0ffh ;
    ioi ld (0x4f),a ;
#endasm
}

void leds_on(void)
{
#asm
    ld a,0  ; leds on ;
    ioi ld (0x48),a ;
#endasm
}

void leds_off(void)
{
#asm
    ld a,0xff  ; leds off ;
    ioi ld (0x48),a ;
#endasm
}

static int wait_rtc(void)
{
#asm
    push de ;
    push hl ;

wait:

    ioi ld (2),a        ; Any write triggers transfer ;
    ioi ld hl,(2)       ; RTC byte 0-1 ;

    ld de,7fffh ;
    and hl,de ;
    jr nz, wait ;

    pop hl ;
    pop de ;
#endasm
}

#include <stdio.h>

int main(void)
{
    int i;

    setup_io();

    while(1)
    {
        leds_on();

        printf("LED ON....\n");

        wait_rtc();

        leds_off();

        printf("LED OFF...\n");

        wait_rtc();
    }
    return 0;
}
