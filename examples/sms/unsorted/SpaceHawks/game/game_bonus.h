#ifndef GAME_BONUS_H
#define GAME_BONUS_H


//for fixPoint
#include "game_data.h"

void bonus_init(void);
void bonus_update( u8 moveAllowed );
//void bonus_updateV( );
void bonus_reset(void);
void bonus_kill(void);

void bonus_pop(fixPoint *enemyPosition) __z88dk_fastcall;

#endif /* GAME_BONUS_H */
