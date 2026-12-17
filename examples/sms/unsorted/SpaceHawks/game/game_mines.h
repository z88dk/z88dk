#ifndef GAME_MINES_H
#define GAME_MINES_H

//for fixPoint
#include "game_data.h"

void mines_init(void);
void mines_update( u8 moveAllowed );// __z88dk_fastcall;
//void mines_updateV( );
void mines_reset(void);
void mines_kill(void);

bool mines_collideBullet(void);
bool mines_collideShip(void);
void mines_launch(fix16 x, fix16 y, u8 count);

#endif /* GAME_MINES_H */
