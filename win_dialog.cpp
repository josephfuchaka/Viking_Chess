#include "win_dialog.hpp"

#include <string>
#include <windows.h>

void win_dialog::ShowError(std::string_view title, std::string_view message)
{
    MessageBoxA(nullptr, std::string(message).c_str(), std::string(title).c_str(),
                MB_OK | MB_ICONERROR);
}

void win_dialog::ShowInfo(std::string_view title, std::string_view message)
{
    MessageBoxA(nullptr, std::string(message).c_str(), std::string(title).c_str(),
                MB_OK | MB_ICONINFORMATION);
}

#include <commdlg.h>
#include <cstring>

std::string win_dialog::OpenFileDialog()
{
    char szFile[260] = { 0 };
    OPENFILENAMEA ofn = { 0 };
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = "Hnefatafl Notation (*.hnef;*.txt)\0*.hnef;*.txt\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = nullptr;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = nullptr;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) == TRUE)
    {
        return ofn.lpstrFile;
    }
    return "";
}

#include <algorithm>

std::string win_dialog::SaveFileDialog(std::string_view defaultFilename)
{
    char szFile[260] = { 0 };
    if (!defaultFilename.empty())
    {
        size_t len = (std::min)(defaultFilename.length(), sizeof(szFile) - 1);
        std::memcpy(szFile, defaultFilename.data(), len);
        szFile[len] = '\0';
    }
    OPENFILENAMEA ofn = { 0 };
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = "Hnefatafl Notation (*.hnef)\0*.hnef\0Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = nullptr;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = nullptr;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

    if (GetSaveFileNameA(&ofn) == TRUE)
    {
        return ofn.lpstrFile;
    }
    return "";
}
