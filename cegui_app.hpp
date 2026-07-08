#pragma once

#include "game_types.hpp"

#include "CEGUI/CEGUI.h"
#include "CEGUI/widgets/Combobox.h"

#include <functional>

struct GameHistoryEntry;

class CeguiApp
{
public:
    using GameTypeChangedHandler = std::function<void(GameType)>;
    using GameModeChangedHandler = std::function<void(GameMode)>;
    using StartRestartHandler = std::function<void()>;
    using NameChangedHandler = std::function<void(const std::string&)>;
    using AIPersonalityChangedHandler = std::function<void(AIPersonality)>;
    using UndoHandler = std::function<void()>;
    using RedoHandler = std::function<void()>;

    using RecordHandler = std::function<void()>;
    using RecordPauseHandler = std::function<void()>;
    using RecordStopHandler = std::function<void()>;
    using RecordPlayHandler = std::function<void()>;
    using ViewSavedGamesHandler = std::function<void()>;

    bool Init(int windowWidth, int windowHeight, const char* datafilesRoot = nullptr);
    void Shutdown();

    void BeginFrame(float deltaSeconds);
    bool InjectInput();
    void Render();

    void SetGameTypeChangedHandler(GameTypeChangedHandler handler);
    void SetSelectedGameType(GameType type);
    void SetGameModeChangedHandler(GameModeChangedHandler handler);
    void SetSelectedGameMode(GameMode mode);
    void SetAIPersonalityChangedHandler(AIPersonalityChangedHandler handler);
    void SetSelectedAIPersonality(AIPersonality personality);
    void SetStartRestartHandler(StartRestartHandler handler);
    void SetUndoHandler(UndoHandler handler);
    void SetRedoHandler(RedoHandler handler);
    void SetUndoEnabled(bool enabled);
    void SetRedoEnabled(bool enabled);
    void SetRecordHandler(RecordHandler handler);
    void SetRecordPauseHandler(RecordPauseHandler handler);
    void SetRecordStopHandler(RecordStopHandler handler);
    void SetRecordPlayHandler(RecordPlayHandler handler);
    void UpdateRecordButtonsState(bool recording, bool paused, bool hasFile);
    void SetViewSavedGamesHandler(ViewSavedGamesHandler handler);
    void ShowHistoryWindow(const std::vector<GameHistoryEntry>& history);
    void SetTurnText(const char* text);
    void SetAttackerNameChangedHandler(NameChangedHandler handler);
    void SetDefenderNameChangedHandler(NameChangedHandler handler);
    void SetAttackerName(const std::string& name);
    void SetDefenderName(const std::string& name);
    std::string GetAttackerName() const;
    std::string GetDefenderName() const;
    bool IsKeyboardCaptured() const;

    void SetImportHandler(std::function<void()> handler);
    void SetExportHandler(std::function<void()> handler);
    void SetReplayFirstHandler(std::function<void()> handler);
    void SetReplayPrevHandler(std::function<void()> handler);
    void SetReplayNextHandler(std::function<void()> handler);
    void SetReplayLastHandler(std::function<void()> handler);
    void SetReplayExitHandler(std::function<void()> handler);

    void SetReplayModeActive(bool active);
    void SetReplayStatusText(const std::string& text);
    void SetReplayNavigationEnabled(bool prevEnabled, bool nextEnabled);

private:
    bool initialized_ = false;
    GameTypeChangedHandler onGameTypeChanged_;
    GameModeChangedHandler onGameModeChanged_;
    StartRestartHandler onStartRestart_;
    NameChangedHandler onAttackerNameChanged_;
    NameChangedHandler onDefenderNameChanged_;
    AIPersonalityChangedHandler onAIPersonalityChanged_;
    UndoHandler onUndo_;
    RedoHandler onRedo_;
    RecordHandler onRecord_;
    RecordPauseHandler onRecordPause_;
    RecordStopHandler onRecordStop_;
    RecordPlayHandler onRecordPlay_;
    ViewSavedGamesHandler onViewSavedGames_;
    std::function<void()> onImport_;
    std::function<void()> onExport_;
    std::function<void()> onReplayFirst_;
    std::function<void()> onReplayPrev_;
    std::function<void()> onReplayNext_;
    std::function<void()> onReplayLast_;
    std::function<void()> onReplayExit_;

    CEGUI::Window* gameplayContainer_ = nullptr;
    CEGUI::Window* replayContainer_ = nullptr;
    CEGUI::Window* replayStatusText_ = nullptr;

    CEGUI::PushButton* importBtn_ = nullptr;
    CEGUI::PushButton* exportBtn_ = nullptr;
    CEGUI::PushButton* replayFirstBtn_ = nullptr;
    CEGUI::PushButton* replayPrevBtn_ = nullptr;
    CEGUI::PushButton* replayNextBtn_ = nullptr;
    CEGUI::PushButton* replayLastBtn_ = nullptr;
    CEGUI::PushButton* replayExitBtn_ = nullptr;

    CEGUI::Combobox* gameTypeCombo_ = nullptr;
    CEGUI::Combobox* gameModeCombo_ = nullptr;
    CEGUI::Combobox* aiPersonalityCombo_ = nullptr;
    CEGUI::Editbox* attackerNameEdit_ = nullptr;
    CEGUI::Editbox* defenderNameEdit_ = nullptr;
    CEGUI::Window* turnText_ = nullptr;
    CEGUI::Window* rulesText_ = nullptr;
    CEGUI::PushButton* undoBtn_ = nullptr;
    CEGUI::PushButton* redoBtn_ = nullptr;
    CEGUI::PushButton* recBtn_ = nullptr;
    CEGUI::PushButton* recPauseBtn_ = nullptr;
    CEGUI::PushButton* recStopBtn_ = nullptr;
    CEGUI::PushButton* recPlayBtn_ = nullptr;
    CEGUI::PushButton* viewSavedBtn_ = nullptr;
    CEGUI::FrameWindow* helpWindow_ = nullptr;
    CEGUI::FrameWindow* historyWindow_ = nullptr;

    void BuildSidebar(int windowWidth, int windowHeight);
    bool OnGameTypeChanged(const CEGUI::EventArgs& args);
    bool OnGameModeChanged(const CEGUI::EventArgs& args);
    bool OnStartRestartClicked(const CEGUI::EventArgs& args);
    bool OnUndoClicked(const CEGUI::EventArgs& args);
    bool OnRedoClicked(const CEGUI::EventArgs& args);
    bool OnRecordClicked(const CEGUI::EventArgs& args);
    bool OnRecordPauseClicked(const CEGUI::EventArgs& args);
    bool OnRecordStopClicked(const CEGUI::EventArgs& args);
    bool OnRecordPlayClicked(const CEGUI::EventArgs& args);
    bool OnViewSavedClicked(const CEGUI::EventArgs& args);
    bool OnAttackerNameChanged(const CEGUI::EventArgs& args);
    bool OnDefenderNameChanged(const CEGUI::EventArgs& args);
    bool OnAiPersonalityChanged(const CEGUI::EventArgs& args);
    bool OnHelpClicked(const CEGUI::EventArgs& args);
    bool OnHelpCloseClicked(const CEGUI::EventArgs& args);
    bool OnHistoryCloseClicked(const CEGUI::EventArgs& args);
    bool OnImportClicked(const CEGUI::EventArgs& args);
    bool OnExportClicked(const CEGUI::EventArgs& args);
    bool OnReplayFirstClicked(const CEGUI::EventArgs& args);
    bool OnReplayPrevClicked(const CEGUI::EventArgs& args);
    bool OnReplayNextClicked(const CEGUI::EventArgs& args);
    bool OnReplayLastClicked(const CEGUI::EventArgs& args);
    bool OnReplayExitClicked(const CEGUI::EventArgs& args);
};
