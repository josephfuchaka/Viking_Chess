#include "sidebar_ui.hpp"

#include <string>

namespace
{
constexpr int kDropdownRowHeight = 30;
constexpr Color kPanelColor{35, 32, 28, 255};
constexpr Color kPanelBorder{80, 70, 60, 255};
constexpr Color kDropdownBg{55, 50, 44, 255};
constexpr Color kDropdownHover{75, 68, 58, 255};
constexpr Color kDropdownOpenBg{48, 44, 38, 255};
constexpr Color kTextPrimary{240, 240, 240, 255};
constexpr Color kTextMuted{180, 180, 180, 255};
} // namespace

bool PointInRect(const Vector2 point, const Rectangle rect)
{
    return point.x >= rect.x && point.x <= rect.x + rect.width && point.y >= rect.y &&
           point.y <= rect.y + rect.height;
}

bool GameTypeDropdown::HandleInput()
{
    const Vector2 mouse = GetMousePosition();
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        return false;

    if (open)
    {
        for (int i = 0; i < GAME_TYPE_COUNT; ++i)
        {
            const Rectangle row{bounds.x, bounds.y + kDropdownRowHeight * (i + 1), bounds.width,
                                static_cast<float>(kDropdownRowHeight)};
            if (!PointInRect(mouse, row))
                continue;

            const bool changed = i != selectedIndex;
            selectedIndex = i;
            open = false;
            return changed;
        }

        if (!PointInRect(mouse, bounds))
        {
            const Rectangle listBounds{
                bounds.x, bounds.y + kDropdownRowHeight, bounds.width,
                static_cast<float>(kDropdownRowHeight * GAME_TYPE_COUNT)};
            if (!PointInRect(mouse, listBounds))
                open = false;
        }
        return false;
    }

    if (PointInRect(mouse, bounds))
    {
        open = !open;
        return false;
    }

    return false;
}

void GameTypeDropdown::Draw(const int x, const int y, const int width)
{
    bounds = Rectangle{static_cast<float>(x), static_cast<float>(y), static_cast<float>(width),
                       static_cast<float>(kDropdownRowHeight)};

    const GameVariantInfo& current = GetGameVariantByIndex(selectedIndex);
    const Vector2 mouse = GetMousePosition();
    const bool headerHover = !open && PointInRect(mouse, bounds);

    DrawRectangleRec(bounds, headerHover ? kDropdownHover : kDropdownBg);
    DrawRectangleLinesEx(bounds, 1.0f, kPanelBorder);
    DrawText(current.name, x + 10, y + 7, 18, kTextPrimary);

    const char* arrow = open ? "^" : "v";
    const int arrowWidth = MeasureText(arrow, 18);
    DrawText(arrow, x + width - arrowWidth - 10, y + 7, 18, kTextMuted);

    if (!open)
        return;

    const float listHeight = static_cast<float>(kDropdownRowHeight * GAME_TYPE_COUNT);
    const Rectangle listBounds{bounds.x, bounds.y + kDropdownRowHeight, bounds.width, listHeight};

    DrawRectangleRec(listBounds, kDropdownOpenBg);
    DrawRectangleLinesEx(listBounds, 1.0f, kPanelBorder);

    for (int i = 0; i < GAME_TYPE_COUNT; ++i)
    {
        const GameVariantInfo& variant = GetGameVariantByIndex(i);
        const Rectangle row{bounds.x, bounds.y + kDropdownRowHeight * (i + 1), bounds.width,
                            static_cast<float>(kDropdownRowHeight)};
        const bool hover = PointInRect(mouse, row);
        const bool selected = i == selectedIndex;

        if (hover || selected)
            DrawRectangleRec(row, selected ? kDropdownHover : Color{65, 58, 50, 255});

        DrawText(variant.name, static_cast<int>(row.x) + 10, static_cast<int>(row.y) + 6, 16,
                 kTextPrimary);
    }
}

void DrawWrappedText(const char* text, const int x, int y, const int maxWidth, const int fontSize,
                     const Color color, const int lineHeight)
{
    std::string line;
    int cursorY = y;

    auto flushLine = [&]() {
        if (!line.empty())
        {
            DrawText(line.c_str(), x, cursorY, fontSize, color);
            cursorY += lineHeight;
            line.clear();
        }
    };

    for (const char* cursor = text; *cursor != '\0'; ++cursor)
    {
        const char ch = *cursor;
        if (ch == ' ')
        {
            const std::string trial = line + ' ';
            if (!line.empty() && MeasureText(trial.c_str(), fontSize) > maxWidth)
                flushLine();
            else if (!line.empty())
                line.push_back(' ');
            continue;
        }

        line.push_back(ch);
        if (MeasureText(line.c_str(), fontSize) > maxWidth)
        {
            if (line.size() <= 1)
            {
                flushLine();
                continue;
            }

            const char last = line.back();
            line.pop_back();
            flushLine();
            line = last;
        }
    }

    flushLine();
}

void DrawSidebarPanel(const int sidePanelX, const int screenWidth, const int boardArea,
                      const Side currentSide, GameTypeDropdown& dropdown,
                      const GameVariantInfo& variant)
{
    DrawRectangle(sidePanelX, 0, screenWidth - sidePanelX, boardArea, kPanelColor);
    DrawLine(sidePanelX, 0, sidePanelX, boardArea, kPanelBorder);

    const int panelX = sidePanelX + 16;
    const int panelWidth = screenWidth - sidePanelX - 32;
    int cursorY = 24;

    DrawText("Game Type", panelX, cursorY, 18, kTextMuted);
    cursorY += 28;
    dropdown.Draw(panelX, cursorY, panelWidth);
    cursorY += dropdown.open ? kDropdownRowHeight * (GAME_TYPE_COUNT + 1) + 10
                             : kDropdownRowHeight + 10;

    DrawText(variant.subtitle, panelX, cursorY, 16, Color{170, 200, 170, 255});
    cursorY += 24;
    DrawWrappedText(variant.description, panelX, cursorY, panelWidth, 15, kTextMuted, 18);
    cursorY += 72;

    DrawLine(panelX, cursorY, panelX + panelWidth, cursorY, kPanelBorder);
    cursorY += 16;

    const char* turnText = (currentSide == Side::Defender) ? "Defenders (light) to move"
                                                            : "Attackers (dark) to move";
    DrawText(turnText, panelX, cursorY, 20, kTextPrimary);
    cursorY += 34;

    DrawText("N: new game", panelX, cursorY, 18, kTextMuted);
    cursorY += 24;
    DrawText("R: reset (no resume)", panelX, cursorY, 18, kTextMuted);
    cursorY += 34;

    DrawText("Click piece, then destination.", panelX, cursorY, 16, kTextMuted);
    cursorY += 20;
    DrawText("Orthogonal slides only.", panelX, cursorY, 16, kTextMuted);
}
