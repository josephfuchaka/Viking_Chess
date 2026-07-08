#pragma once

#include <string_view>

namespace win_dialog
{
void ShowError(std::string_view title, std::string_view message);
void ShowInfo(std::string_view title, std::string_view message);
std::string OpenFileDialog();
std::string SaveFileDialog(std::string_view defaultFilename = "");
}
