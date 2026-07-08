#pragma once

#include "game_types.hpp"
#include "raylib.h"

struct GameTypeDropdown
{
    int selectedIndex = GameTypeToIndex(GameType::FetlarHnefatafl);
    bool open = false;
    Rectangle bounds{};

    void SetSelected(GameType type) { selectedIndex = GameTypeToIndex(type); }

    GameType SelectedType() const { return IndexToGameType(selectedIndex); }

    // Returns true when the user picks a different game type.
    bool HandleInput();

    void Draw(int x, int y, int width);
};

void DrawSidebarPanel(int sidePanelX, int screenWidth, int boardArea, Side currentSide,
                      GameTypeDropdown& dropdown, const GameVariantInfo& variant);

bool PointInRect(Vector2 point, Rectangle rect);
