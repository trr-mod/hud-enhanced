// The items of the level, for what runs on the game's thread: Lara, enemies, doors, things to pick up.
#pragma once
#include <cstdint>

#include "games.h"

namespace items {

inline uint8_t* all() { return tomb::at<uint8_t*>(tomb::now->world.items); }   // null: no level
inline uint8_t* item(int number) { return all() + static_cast<size_t>(number) * tomb::ITEM_STRIDE; }
inline const uint8_t* object(int kind) { return &tomb::at<const uint8_t>(tomb::now->world.objects + static_cast<uint32_t>(kind) * tomb::OBJECT_STRIDE); }
inline bool lives(int kind) { return kind >= 0 && object(kind)[tomb::OBJECT_FLAGS] & 2; }

// fn(number, item): each one that is in a room now. What has been taken, blown up or has gone away is in none.
template <class Fn> void each(Fn fn) {
    const uint8_t* rooms = tomb::at<const uint8_t*>(tomb::now->world.rooms);
    const int count = tomb::at<const int16_t>(tomb::now->world.room_count);
    int left = 0x8000;                            // (more than there can be: a list that goes round has an end too)
    for (int r = 0; rooms && r < count; ++r)
        for (int i = *reinterpret_cast<const int16_t*>(rooms + r * tomb::ROOM_SIZE + tomb::ROOM_ITEM_LIST); i >= 0 && left-- > 0;) {
            fn(i, item(i));
            i = tomb::field<int16_t>(item(i), tomb::ITEM_NEXT_ITEM);
        }
}

}  // namespace items
