#pragma once

#include <cstdint>
#include <cstring>

enum class MsgType : uint8_t
{
    JOIN = 1,
    START = 2,
    STATE = 3,
    MOVE = 4,
    ERR_MOVE = 5,
    GAME_OVER = 6,
    BUSY = 7
};

#pragma pack(push, 1)
struct Packet
{
    MsgType type{};
    uint8_t player{0};   // 1 (X) или 2 (O)
    uint8_t row{0};      // 0..2
    uint8_t col{0};      // 0..2
    uint8_t winner{0};   // 0 - нет, 1 - X, 2 - O, 3 - ничья
    char board[9]{};     // Поле 3x3
};
#pragma pack(pop)
