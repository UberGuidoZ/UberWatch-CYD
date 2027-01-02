// UberWatch -- ROOM CHECK's screen, from MODE. See room_check.h.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>

enum class RoomHit : uint8_t { NONE, BACK, START, FINISH, MORE, ROW };

void    uiRoomInit();                         // the list from its first page
void    uiRoomTick(TFT_eSPI& t, uint32_t now);
// `row`: which RoomCheck::at() a ROW is. Answers without acting, but for MORE's page.
RoomHit uiRoomHit(TFT_eSPI& t, int x, int y, int* row);
void    uiRoomMore();
