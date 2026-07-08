#include "raylib.h"
#include "rlgl.h"

#include "cegui_app.hpp"
#include "win_dialog.hpp"
#include "database.hpp"
#include "CEGUI/Exceptions.h"

#include "CEGUI/DefaultResourceProvider.h"
#include "CEGUI/RendererModules/OpenGL/GL3Renderer.h"
#include "CEGUI/widgets/Combobox.h"
#include "CEGUI/widgets/ListboxTextItem.h"
#include "CEGUI/widgets/Editbox.h"
#include "CEGUI/widgets/PushButton.h"

#include <string>
namespace
{
constexpr const char* kCeguiDatafilesRoot = "data/cegui";

void SetResourceDirectory(CEGUI::DefaultResourceProvider& provider, const char* group,
                            const std::string& root, const char* folder)
{
    provider.setResourceGroupDirectory(group, (root + "/" + folder).c_str());
}

CEGUI::Key::Scan RaylibKeyToCegui(const int key)
{
    if (key >= KEY_A && key <= KEY_Z)
        return static_cast<CEGUI::Key::Scan>(CEGUI::Key::A + (key - KEY_A));
    if (key >= KEY_ZERO && key <= KEY_NINE)
        return static_cast<CEGUI::Key::Scan>(CEGUI::Key::Zero + (key - KEY_ZERO));
    if (key >= KEY_KP_0 && key <= KEY_KP_9)
        return static_cast<CEGUI::Key::Scan>(CEGUI::Key::Numpad0 + (key - KEY_KP_0));

    switch (key)
    {
    case KEY_SPACE:        return CEGUI::Key::Space;
    case KEY_ESCAPE:       return CEGUI::Key::Escape;
    case KEY_ENTER:        return CEGUI::Key::Return;
    case KEY_TAB:          return CEGUI::Key::Tab;
    case KEY_BACKSPACE:    return CEGUI::Key::Backspace;
    case KEY_UP:           return CEGUI::Key::ArrowUp;
    case KEY_DOWN:         return CEGUI::Key::ArrowDown;
    case KEY_LEFT:         return CEGUI::Key::ArrowLeft;
    case KEY_RIGHT:        return CEGUI::Key::ArrowRight;
    case KEY_DELETE:       return CEGUI::Key::Delete;
    case KEY_HOME:         return CEGUI::Key::Home;
    case KEY_END:          return CEGUI::Key::End;
    case KEY_PAGE_UP:      return CEGUI::Key::PageUp;
    case KEY_PAGE_DOWN:    return CEGUI::Key::PageDown;
    default:               return CEGUI::Key::Unknown;
    }
}
} // namespace

bool CeguiApp::Init(const int windowWidth, const int windowHeight, const char* datafilesRoot)
{
    if (initialized_)
        return true;

    const std::string root = datafilesRoot ? datafilesRoot : kCeguiDatafilesRoot;

    CEGUI::OpenGL3Renderer::bootstrapSystem();
    CEGUI::Logger::getSingleton().setLoggingLevel(CEGUI::Errors);
    auto* provider = static_cast<CEGUI::DefaultResourceProvider*>(
        CEGUI::System::getSingleton().getResourceProvider());

    SetResourceDirectory(*provider, "schemas", root, "xml_schemas");
    SetResourceDirectory(*provider, "imagesets", root, "imagesets");
    SetResourceDirectory(*provider, "fonts", root, "fonts");
    SetResourceDirectory(*provider, "looknfeel", root, "looknfeel");
    SetResourceDirectory(*provider, "layouts", root, "layouts");
    SetResourceDirectory(*provider, "lua_scripts", root, "lua_scripts");
    SetResourceDirectory(*provider, "scheme", root, "schemes");

    CEGUI::ImageManager::setImagesetDefaultResourceGroup("imagesets");
    CEGUI::Scheme::setDefaultResourceGroup("scheme");
    CEGUI::Font::setDefaultResourceGroup("fonts");
    CEGUI::WidgetLookManager::setDefaultResourceGroup("looknfeel");
    CEGUI::WindowManager::setDefaultResourceGroup("layouts");

    CEGUI::XMLParser* parser = CEGUI::System::getSingleton().getXMLParser();
    if (parser && parser->isPropertyPresent("SchemaDefaultResourceGroup"))
    {
        parser->setProperty("SchemaDefaultResourceGroup", "schemas");
    }

    try
    {
        CEGUI::System::getSingleton().getRenderer()->setDisplaySize(
            CEGUI::Sizef(static_cast<float>(windowWidth), static_cast<float>(windowHeight)));

        CEGUI::SchemeManager::getSingleton().createFromFile("TaharezLook.scheme");
        CEGUI::FontManager::getSingleton().createFromFile("DejaVuSans-10.font");
        CEGUI::System::getSingleton().getDefaultGUIContext().setDefaultFont(
            &CEGUI::FontManager::getSingleton().get("DejaVuSans-10"));

        CEGUI::System::getSingleton().getDefaultGUIContext().getMouseCursor().setDefaultImage("TaharezLook/MouseArrow");

        BuildSidebar(windowWidth, windowHeight);
    }
    catch (const CEGUI::Exception& e)
    {
        win_dialog::ShowError("CEGUI Exception", e.getMessage().c_str());
        return false;
    }
    catch (const std::exception& e)
    {
        win_dialog::ShowError("Std Exception", e.what());
        return false;
    }

    initialized_ = true;
    return true;
}

void CeguiApp::Shutdown()
{
    if (!initialized_)
        return;

    CEGUI::OpenGL3Renderer::destroySystem();
    initialized_ = false;
    gameTypeCombo_ = nullptr;
    gameModeCombo_ = nullptr;
    turnText_ = nullptr;
    rulesText_ = nullptr;
}

void CeguiApp::BuildSidebar(const int windowWidth, const int windowHeight)
{
    CEGUI::WindowManager& wm = CEGUI::WindowManager::getSingleton();
    CEGUI::GUIContext& guiContext = CEGUI::System::getSingleton().getDefaultGUIContext();

    CEGUI::Window* root = guiContext.getRootWindow();
    if (!root)
    {
        root = wm.createWindow("DefaultWindow", "RootWindow");
        root->setSize(CEGUI::USize(CEGUI::UDim(1, 0), CEGUI::UDim(1, 0)));
        root->setMousePassThroughEnabled(true);
        guiContext.setRootWindow(root);
    }
    const float sideX = static_cast<float>(windowWidth - 320);
    const float sideW = 320.0f;
    const float sideH = static_cast<float>(windowHeight - 40);

    auto* panel = static_cast<CEGUI::FrameWindow*>(
        wm.createWindow("TaharezLook/FrameWindow", "Sidebar"));
    panel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, sideX), CEGUI::UDim(0, 0)));
    panel->setSize(CEGUI::USize(CEGUI::UDim(0, sideW), CEGUI::UDim(0, sideH)));
    panel->setText("Game Menu");
    panel->setDragMovingEnabled(false);
    panel->setSizingEnabled(false);
    root->addChild(panel);

    auto* gameTypeLabel = wm.createWindow("TaharezLook/StaticText", "GameTypeLabel");
    gameTypeLabel->setText("Game Type");
    gameTypeLabel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 25)));
    gameTypeLabel->setSize(CEGUI::USize(CEGUI::UDim(0, 120), CEGUI::UDim(0, 20)));
    panel->addChild(gameTypeLabel);

    gameTypeCombo_ = static_cast<CEGUI::Combobox*>(wm.createWindow("TaharezLook/Combobox", "GameTypeCombo"));
    gameTypeCombo_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 45)));
    gameTypeCombo_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 200)));
    gameTypeCombo_->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted,
                                  CEGUI::Event::Subscriber(&CeguiApp::OnGameTypeChanged, this));

    for (int i = 0; i < GAME_TYPE_COUNT; ++i)
    {
        auto* item = new CEGUI::ListboxTextItem(GetGameVariantByIndex(i).name);
        gameTypeCombo_->addItem(item);
    }

    gameTypeCombo_->setItemSelectState(GameTypeToIndex(GameType::FetlarHnefatafl), true);
    panel->addChild(gameTypeCombo_);

    auto* gameModeLabel = wm.createWindow("TaharezLook/StaticText", "GameModeLabel");
    gameModeLabel->setText("Game Mode");
    gameModeLabel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 75)));
    gameModeLabel->setSize(CEGUI::USize(CEGUI::UDim(0, 120), CEGUI::UDim(0, 20)));
    panel->addChild(gameModeLabel);

    gameModeCombo_ = static_cast<CEGUI::Combobox*>(wm.createWindow("TaharezLook/Combobox", "GameModeCombo"));
    gameModeCombo_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 95)));
    gameModeCombo_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 200)));
    gameModeCombo_->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted,
                                   CEGUI::Event::Subscriber(&CeguiApp::OnGameModeChanged, this));

    for (int i = 0; i < 4; ++i)
    {
        auto* item = new CEGUI::ListboxTextItem(GameModeToString(static_cast<GameMode>(i)));
        gameModeCombo_->addItem(item);
    }
    gameModeCombo_->setItemSelectState(static_cast<size_t>(0), true);
    panel->addChild(gameModeCombo_);

    auto* aiPersonalityLabel = wm.createWindow("TaharezLook/StaticText", "AiPersonalityLabel");
    aiPersonalityLabel->setText("AI Personality");
    aiPersonalityLabel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 125)));
    aiPersonalityLabel->setSize(CEGUI::USize(CEGUI::UDim(0, 120), CEGUI::UDim(0, 20)));
    panel->addChild(aiPersonalityLabel);

    aiPersonalityCombo_ = static_cast<CEGUI::Combobox*>(wm.createWindow("TaharezLook/Combobox", "AiPersonalityCombo"));
    aiPersonalityCombo_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 145)));
    aiPersonalityCombo_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 200)));
    aiPersonalityCombo_->subscribeEvent(CEGUI::Combobox::EventListSelectionAccepted,
                                        CEGUI::Event::Subscriber(&CeguiApp::OnAiPersonalityChanged, this));

    for (int i = 0; i < 3; ++i)
    {
        auto* item = new CEGUI::ListboxTextItem(AIPersonalityToString(static_cast<AIPersonality>(i)));
        aiPersonalityCombo_->addItem(item);
    }
    aiPersonalityCombo_->setItemSelectState(static_cast<size_t>(0), true);
    panel->addChild(aiPersonalityCombo_);

    auto* recLabel = wm.createWindow("TaharezLook/StaticText", "RecLabel");
    recLabel->setText("Match Recorder");
    recLabel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 180)));
    recLabel->setSize(CEGUI::USize(CEGUI::UDim(0, 120), CEGUI::UDim(0, 18)));
    panel->addChild(recLabel);

    float btnW = (sideW - 40 - 15) / 4.0f;

    recBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "RecBtn"));
    recBtn_->setText("[colour='FFFF3333']Rec");
    recBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 200)));
    recBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, btnW), CEGUI::UDim(0, 30)));
    recBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                            CEGUI::Event::Subscriber(&CeguiApp::OnRecordClicked, this));
    panel->addChild(recBtn_);

    recPauseBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "RecPauseBtn"));
    recPauseBtn_->setText("[colour='FFFFCC00']Pause");
    recPauseBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14 + btnW + 5), CEGUI::UDim(0, 200)));
    recPauseBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, btnW), CEGUI::UDim(0, 30)));
    recPauseBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                 CEGUI::Event::Subscriber(&CeguiApp::OnRecordPauseClicked, this));
    panel->addChild(recPauseBtn_);

    recStopBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "RecStopBtn"));
    recStopBtn_->setText("[colour='FF999999']Stop");
    recStopBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14 + 2 * (btnW + 5)), CEGUI::UDim(0, 200)));
    recStopBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, btnW), CEGUI::UDim(0, 30)));
    recStopBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                CEGUI::Event::Subscriber(&CeguiApp::OnRecordStopClicked, this));
    panel->addChild(recStopBtn_);

    recPlayBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "RecPlayBtn"));
    recPlayBtn_->setText("[colour='FF33CC33']Play");
    recPlayBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14 + 3 * (btnW + 5)), CEGUI::UDim(0, 200)));
    recPlayBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, btnW), CEGUI::UDim(0, 30)));
    recPlayBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                CEGUI::Event::Subscriber(&CeguiApp::OnRecordPlayClicked, this));
    panel->addChild(recPlayBtn_);

    auto* startBtn = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "StartBtn"));
    startBtn->setText("Start / Restart");
    startBtn->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 240)));
    startBtn->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 30)));
    startBtn->subscribeEvent(CEGUI::PushButton::EventClicked,
                            CEGUI::Event::Subscriber(&CeguiApp::OnStartRestartClicked, this));
    panel->addChild(startBtn);

    undoBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "UndoBtn"));
    undoBtn_->setText("Undo");
    undoBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 275)));
    undoBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, (sideW - 40) / 2 - 5), CEGUI::UDim(0, 30)));
    undoBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                             CEGUI::Event::Subscriber(&CeguiApp::OnUndoClicked, this));
    panel->addChild(undoBtn_);

    redoBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "RedoBtn"));
    redoBtn_->setText("Redo");
    redoBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14 + (sideW - 40) / 2 + 5), CEGUI::UDim(0, 275)));
    redoBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, (sideW - 40) / 2 - 5), CEGUI::UDim(0, 30)));
    redoBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                             CEGUI::Event::Subscriber(&CeguiApp::OnRedoClicked, this));
    panel->addChild(redoBtn_);

    auto* attackerNameLabel = wm.createWindow("TaharezLook/StaticText", "AttackerNameLabel");
    attackerNameLabel->setText("Attacker Name (Dark)");
    attackerNameLabel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 315)));
    attackerNameLabel->setSize(CEGUI::USize(CEGUI::UDim(0, 150), CEGUI::UDim(0, 20)));
    panel->addChild(attackerNameLabel);

    attackerNameEdit_ = static_cast<CEGUI::Editbox*>(wm.createWindow("TaharezLook/Editbox", "AttackerNameEdit"));
    attackerNameEdit_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 335)));
    attackerNameEdit_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 24)));
    attackerNameEdit_->setText("Player 1");
    attackerNameEdit_->subscribeEvent(CEGUI::Editbox::EventTextChanged,
                                      CEGUI::Event::Subscriber(&CeguiApp::OnAttackerNameChanged, this));
    panel->addChild(attackerNameEdit_);

    auto* defenderNameLabel = wm.createWindow("TaharezLook/StaticText", "DefenderNameLabel");
    defenderNameLabel->setText("Defender Name (Light)");
    defenderNameLabel->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 365)));
    defenderNameLabel->setSize(CEGUI::USize(CEGUI::UDim(0, 150), CEGUI::UDim(0, 20)));
    panel->addChild(defenderNameLabel);

    defenderNameEdit_ = static_cast<CEGUI::Editbox*>(wm.createWindow("TaharezLook/Editbox", "DefenderNameEdit"));
    defenderNameEdit_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 385)));
    defenderNameEdit_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 24)));
    defenderNameEdit_->setText("Player 2");
    defenderNameEdit_->subscribeEvent(CEGUI::Editbox::EventTextChanged,
                                      CEGUI::Event::Subscriber(&CeguiApp::OnDefenderNameChanged, this));
    panel->addChild(defenderNameEdit_);

    turnText_ = wm.createWindow("TaharezLook/StaticText", "TurnText");
    turnText_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 420)));
    turnText_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 24)));
    turnText_->setText("Defenders (light) to move");
    panel->addChild(turnText_);

    float smallBtnW = (sideW - 40 - 10) / 2.0f;

    auto* helpBtn = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "HelpBtn"));
    helpBtn->setText("Help & Guide");
    helpBtn->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 455)));
    helpBtn->setSize(CEGUI::USize(CEGUI::UDim(0, smallBtnW), CEGUI::UDim(0, 30)));
    helpBtn->subscribeEvent(CEGUI::PushButton::EventClicked,
                            CEGUI::Event::Subscriber(&CeguiApp::OnHelpClicked, this));
    panel->addChild(helpBtn);

    viewSavedBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ViewSavedBtn"));
    viewSavedBtn_->setText("Saved Games");
    viewSavedBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14 + smallBtnW + 10), CEGUI::UDim(0, 455)));
    viewSavedBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, smallBtnW), CEGUI::UDim(0, 30)));
    viewSavedBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                  CEGUI::Event::Subscriber(&CeguiApp::OnViewSavedClicked, this));
    panel->addChild(viewSavedBtn_);

    helpWindow_ = static_cast<CEGUI::FrameWindow*>(wm.createWindow("TaharezLook/FrameWindow", "HelpWindow"));
    helpWindow_->setPosition(CEGUI::UVector2(CEGUI::UDim(0.15f, 0), CEGUI::UDim(0.1f, 0)));
    helpWindow_->setSize(CEGUI::USize(CEGUI::UDim(0.7f, 0), CEGUI::UDim(0.8f, 0)));
    helpWindow_->setText("Viking Chess - Game Rules & Guide");
    helpWindow_->setCloseButtonEnabled(true);
    helpWindow_->setVisible(false);
    helpWindow_->subscribeEvent(CEGUI::FrameWindow::EventCloseClicked,
                                CEGUI::Event::Subscriber(&CeguiApp::OnHelpCloseClicked, this));
    root->addChild(helpWindow_);

    auto* helpWindowText = wm.createWindow("TaharezLook/StaticText", "HelpWindowText");
    helpWindowText->setPosition(CEGUI::UVector2(CEGUI::UDim(0.02f, 0), CEGUI::UDim(0.02f, 0)));
    helpWindowText->setSize(CEGUI::USize(CEGUI::UDim(0.96f, 0), CEGUI::UDim(0.85f, 0)));
    helpWindowText->setProperty("VertScrollbar", "true");
    helpWindowText->setProperty("HorzFormatting", "WordWrapLeftAligned");
    
    std::string guide = 
        "=== VIKING CHESS (HNEFATAFL) HELP GUIDE ===\n\n"
        "Viking Chess (or Hnefatafl) is an ancient Norse board game played between two unequal sides: the Defenders (light pieces) and the Attackers (dark pieces).\n\n"
        "--- OBJECT OF THE GAME ---\n"
        "* Defenders: Help the King (golden piece) escape the board by reaching any of the four corner squares.\n"
        "* Attackers: Capture the King before he can escape.\n\n"
        "--- BASIC MOVES ---\n"
        "* All pieces (including the King) move like Rooks in Chess: any number of empty squares horizontally or vertically. No diagonal moves, and no jumping over pieces.\n\n"
        "--- PIECE CAPTURING ---\n"
        "* Pieces are captured by sandwiching an opponent's piece orthogonally between two of your own pieces (or between one of your pieces and a special hostile square like the throne or corners). This is called custodian capture.\n\n"
        "--- GAME VARIATION RULES ---\n"
        "1. Tablut (9x9 board)\n"
        "   * The King starts on the central throne.\n"
        "   * King escapes by reaching any edge square.\n"
        "   * Attacking King requires 4 attackers if on throne, 3 if adjacent, and 2 if elsewhere.\n"
        "2. Ard Ri (7x7 board)\n"
        "   * A small, fast-paced variant played on a 7x7 grid.\n"
        "   * Rules are similar to Tablut, but in a compact space.\n"
        "3. Copenhagen (11x11 board)\n"
        "   * Features Shield-Wall captures (capturing a line of pieces pressed against the board edge).\n"
        "   * Corners are hostile to all pieces except the King.\n"
        "4. Fetlar Hnefatafl (11x11 board)\n"
        "   * The standard historical variant.\n"
        "   * King must reach the corner squares to escape.\n\n"
        "--- SIDEBAR CONTROLS ---\n"
        "* Game Type: Select different board sizes and rule variants.\n"
        "* Game Mode:\n"
        "  - Human vs Human: Local two-player pass-and-play.\n"
        "  - Human vs AI: You play as Defenders; Computer plays as Attackers.\n"
        "  - AI vs Human: Computer plays as Defenders; You play as Attackers.\n"
        "  - AI vs AI: Two AI personalities play against each other.\n"
        "* AI Personality:\n"
        "  - The Berserker: Highly aggressive, values piece captures above all.\n"
        "  - The Shieldmaiden: Extremely defensive, clusters defenders around the King.\n"
        "  - The Seer: Deep positional lookahead (Minimax search), planning responses 3 plies deep.\n"
        "* Player Names: Customize the names of both competitors.\n"
        "* Start / Restart: Reset the board to the starting state and begin a new match.\n\n"
        "--- KEYBOARD SHORTCUTS ---\n"
        "* N: Start a new game and auto-save.\n"
        "* R: Reset board to starting position and clear history (does not resume auto-save).";

    helpWindowText->setText(guide);
    helpWindow_->addChild(helpWindowText);

    auto* closeBtn = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "HelpCloseBtn"));
    closeBtn->setText("Close");
    closeBtn->setPosition(CEGUI::UVector2(CEGUI::UDim(0.4f, 0), CEGUI::UDim(0.89f, 0)));
    closeBtn->setSize(CEGUI::USize(CEGUI::UDim(0.2f, 0), CEGUI::UDim(0.08f, 0)));
    closeBtn->subscribeEvent(CEGUI::PushButton::EventClicked,
                             CEGUI::Event::Subscriber(&CeguiApp::OnHelpCloseClicked, this));
    helpWindow_->addChild(closeBtn);

    historyWindow_ = static_cast<CEGUI::FrameWindow*>(wm.createWindow("TaharezLook/FrameWindow", "HistoryWindow"));
    historyWindow_->setPosition(CEGUI::UVector2(CEGUI::UDim(0.2f, 0), CEGUI::UDim(0.15f, 0)));
    historyWindow_->setSize(CEGUI::USize(CEGUI::UDim(0.6f, 0), CEGUI::UDim(0.7f, 0)));
    historyWindow_->setText("Viking Chess - Completed Games History");
    historyWindow_->setCloseButtonEnabled(true);
    historyWindow_->setVisible(false);
    historyWindow_->subscribeEvent(CEGUI::FrameWindow::EventCloseClicked,
                                   CEGUI::Event::Subscriber(&CeguiApp::OnHistoryCloseClicked, this));
    root->addChild(historyWindow_);

    auto* historyText = wm.createWindow("TaharezLook/StaticText", "HistoryText");
    historyText->setPosition(CEGUI::UVector2(CEGUI::UDim(0.02f, 0), CEGUI::UDim(0.02f, 0)));
    historyText->setSize(CEGUI::USize(CEGUI::UDim(0.96f, 0), CEGUI::UDim(0.85f, 0)));
    historyText->setProperty("VertScrollbar", "true");
    historyText->setProperty("HorzFormatting", "WordWrapLeftAligned");
    historyWindow_->addChild(historyText);

    auto* historyCloseBtn = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "HistoryCloseBtn"));
    historyCloseBtn->setText("Close");
    historyCloseBtn->setPosition(CEGUI::UVector2(CEGUI::UDim(0.4f, 0), CEGUI::UDim(0.89f, 0)));
    historyCloseBtn->setSize(CEGUI::USize(CEGUI::UDim(0.2f, 0), CEGUI::UDim(0.08f, 0)));
    historyCloseBtn->subscribeEvent(CEGUI::PushButton::EventClicked,
                                     CEGUI::Event::Subscriber(&CeguiApp::OnHistoryCloseClicked, this));
    historyWindow_->addChild(historyCloseBtn);

    // Create the gameplay container and replay container
    gameplayContainer_ = wm.createWindow("DefaultWindow", "GameplayContainer");
    gameplayContainer_->setSize(CEGUI::USize(CEGUI::UDim(1, 0), CEGUI::UDim(1, 0)));
    gameplayContainer_->setMousePassThroughEnabled(true);
    panel->addChild(gameplayContainer_);

    replayContainer_ = wm.createWindow("DefaultWindow", "ReplayContainer");
    replayContainer_->setSize(CEGUI::USize(CEGUI::UDim(1, 0), CEGUI::UDim(1, 0)));
    replayContainer_->setMousePassThroughEnabled(true);
    replayContainer_->setVisible(false);
    panel->addChild(replayContainer_);

    // Reparent standard gameplay controls to the gameplay container
    const char* gameplayWidgets[] = {
        "GameTypeLabel", "GameTypeCombo", "GameModeLabel", "GameModeCombo",
        "AiPersonalityLabel", "AiPersonalityCombo", "RecLabel", "RecBtn",
        "RecPauseBtn", "RecStopBtn", "RecPlayBtn", "StartBtn", "UndoBtn",
        "RedoBtn", "AttackerNameLabel", "AttackerNameEdit", "DefenderNameLabel",
        "DefenderNameEdit", "TurnText", "HelpBtn", "ViewSavedBtn"
    };

    for (const char* name : gameplayWidgets)
    {
        try
        {
            gameplayContainer_->addChild(panel->getChild(name));
        }
        catch (const std::exception&)
        {
            // Safeguard if a widget name is missing or misspelled
        }
    }

    // Add Import/Export buttons to the gameplay container at Y = 495
    importBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ImportBtn"));
    importBtn_->setText("Import Game");
    importBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 495)));
    importBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, smallBtnW), CEGUI::UDim(0, 30)));
    importBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                               CEGUI::Event::Subscriber(&CeguiApp::OnImportClicked, this));
    gameplayContainer_->addChild(importBtn_);

    exportBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ExportBtn"));
    exportBtn_->setText("Export Game");
    exportBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14 + smallBtnW + 10), CEGUI::UDim(0, 495)));
    exportBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, smallBtnW), CEGUI::UDim(0, 30)));
    exportBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                               CEGUI::Event::Subscriber(&CeguiApp::OnExportClicked, this));
    gameplayContainer_->addChild(exportBtn_);

    // Create Replay controls inside replayContainer_
    auto* replayTitle = wm.createWindow("TaharezLook/StaticText", "ReplayTitle");
    replayTitle->setText("[colour='FFCC9900']REPLAY MODE");
    replayTitle->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 25)));
    replayTitle->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 24)));
    replayTitle->setProperty("HorzFormatting", "HorzCentred");
    replayContainer_->addChild(replayTitle);

    replayStatusText_ = wm.createWindow("TaharezLook/StaticText", "ReplayStatus");
    replayStatusText_->setText("Move 0 / 0");
    replayStatusText_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 60)));
    replayStatusText_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 40)));
    replayStatusText_->setProperty("HorzFormatting", "WordWrapCentred");
    replayContainer_->addChild(replayStatusText_);

    float playBtnW = 60.0f;
    float startX = 19.0f;
    float playY = 120.0f;

    replayFirstBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ReplayFirstBtn"));
    replayFirstBtn_->setText("<<");
    replayFirstBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, startX), CEGUI::UDim(0, playY)));
    replayFirstBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, playBtnW), CEGUI::UDim(0, 30)));
    replayFirstBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                    CEGUI::Event::Subscriber(&CeguiApp::OnReplayFirstClicked, this));
    replayContainer_->addChild(replayFirstBtn_);

    replayPrevBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ReplayPrevBtn"));
    replayPrevBtn_->setText("<");
    replayPrevBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, startX + playBtnW + 10), CEGUI::UDim(0, playY)));
    replayPrevBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, playBtnW), CEGUI::UDim(0, 30)));
    replayPrevBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                   CEGUI::Event::Subscriber(&CeguiApp::OnReplayPrevClicked, this));
    replayContainer_->addChild(replayPrevBtn_);

    replayNextBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ReplayNextBtn"));
    replayNextBtn_->setText(">");
    replayNextBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, startX + 2 * (playBtnW + 10)), CEGUI::UDim(0, playY)));
    replayNextBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, playBtnW), CEGUI::UDim(0, 30)));
    replayNextBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                   CEGUI::Event::Subscriber(&CeguiApp::OnReplayNextClicked, this));
    replayContainer_->addChild(replayNextBtn_);

    replayLastBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ReplayLastBtn"));
    replayLastBtn_->setText(">>");
    replayLastBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, startX + 3 * (playBtnW + 10)), CEGUI::UDim(0, playY)));
    replayLastBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, playBtnW), CEGUI::UDim(0, 30)));
    replayLastBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                   CEGUI::Event::Subscriber(&CeguiApp::OnReplayLastClicked, this));
    replayContainer_->addChild(replayLastBtn_);

    replayExitBtn_ = static_cast<CEGUI::PushButton*>(wm.createWindow("TaharezLook/Button", "ReplayExitBtn"));
    replayExitBtn_->setText("Exit Replay");
    replayExitBtn_->setPosition(CEGUI::UVector2(CEGUI::UDim(0, 14), CEGUI::UDim(0, 170)));
    replayExitBtn_->setSize(CEGUI::USize(CEGUI::UDim(0, sideW - 40), CEGUI::UDim(0, 35)));
    replayExitBtn_->subscribeEvent(CEGUI::PushButton::EventClicked,
                                   CEGUI::Event::Subscriber(&CeguiApp::OnReplayExitClicked, this));
    replayContainer_->addChild(replayExitBtn_);
}

bool CeguiApp::OnGameTypeChanged(const CEGUI::EventArgs&)
{
    if (!gameTypeCombo_ || !onGameTypeChanged_)
        return true;

    const CEGUI::ListboxItem* item = gameTypeCombo_->getSelectedItem();
    const int index =
        item != nullptr ? static_cast<int>(gameTypeCombo_->getItemIndex(item)) : -1;
    if (index < 0 || index >= GAME_TYPE_COUNT)
        return true;

    const GameType type = IndexToGameType(index);
    if (rulesText_ != nullptr)
        rulesText_->setText(GetGameVariant(type).description);

    onGameTypeChanged_(type);
    return true;
}

void CeguiApp::SetGameTypeChangedHandler(const GameTypeChangedHandler handler)
{
    onGameTypeChanged_ = std::move(handler);
}

void CeguiApp::SetSelectedGameType(const GameType type)
{
    if (gameTypeCombo_ != nullptr)
        gameTypeCombo_->setItemSelectState(GameTypeToIndex(type), true);
    if (rulesText_ != nullptr)
        rulesText_->setText(GetGameVariant(type).description);
}

bool CeguiApp::OnGameModeChanged(const CEGUI::EventArgs&)
{
    if (!gameModeCombo_ || !onGameModeChanged_)
        return true;

    const CEGUI::ListboxItem* item = gameModeCombo_->getSelectedItem();
    const int index =
        item != nullptr ? static_cast<int>(gameModeCombo_->getItemIndex(item)) : -1;
    if (index < 0 || index >= 4)
        return true;

    onGameModeChanged_(static_cast<GameMode>(index));
    return true;
}

void CeguiApp::SetGameModeChangedHandler(const GameModeChangedHandler handler)
{
    onGameModeChanged_ = std::move(handler);
}

void CeguiApp::SetSelectedGameMode(const GameMode mode)
{
    if (gameModeCombo_ != nullptr)
        gameModeCombo_->setItemSelectState(static_cast<size_t>(mode), true);
}

bool CeguiApp::OnAiPersonalityChanged(const CEGUI::EventArgs&)
{
    if (!aiPersonalityCombo_ || !onAIPersonalityChanged_)
        return true;

    const CEGUI::ListboxItem* item = aiPersonalityCombo_->getSelectedItem();
    const int index =
        item != nullptr ? static_cast<int>(aiPersonalityCombo_->getItemIndex(item)) : -1;
    if (index < 0 || index >= 3)
        return true;

    onAIPersonalityChanged_(static_cast<AIPersonality>(index));
    return true;
}

void CeguiApp::SetAIPersonalityChangedHandler(const AIPersonalityChangedHandler handler)
{
    onAIPersonalityChanged_ = std::move(handler);
}

void CeguiApp::SetSelectedAIPersonality(const AIPersonality personality)
{
    if (aiPersonalityCombo_ != nullptr)
        aiPersonalityCombo_->setItemSelectState(static_cast<size_t>(personality), true);
}

void CeguiApp::SetTurnText(const char* text)
{
    if (turnText_ != nullptr)
        turnText_->setText(text);
}

void CeguiApp::SetStartRestartHandler(StartRestartHandler handler)
{
    onStartRestart_ = std::move(handler);
}

bool CeguiApp::OnStartRestartClicked(const CEGUI::EventArgs&)
{
    if (onStartRestart_)
        onStartRestart_();
    return true;
}

void CeguiApp::SetUndoHandler(UndoHandler handler)
{
    onUndo_ = std::move(handler);
}

void CeguiApp::SetRedoHandler(RedoHandler handler)
{
    onRedo_ = std::move(handler);
}

void CeguiApp::SetUndoEnabled(bool enabled)
{
    if (undoBtn_ != nullptr)
        undoBtn_->setEnabled(enabled);
}

void CeguiApp::SetRedoEnabled(bool enabled)
{
    if (redoBtn_ != nullptr)
        redoBtn_->setEnabled(enabled);
}

bool CeguiApp::OnUndoClicked(const CEGUI::EventArgs&)
{
    if (onUndo_)
        onUndo_();
    return true;
}

bool CeguiApp::OnRedoClicked(const CEGUI::EventArgs&)
{
    if (onRedo_)
        onRedo_();
    return true;
}

void CeguiApp::SetRecordHandler(RecordHandler handler)
{
    onRecord_ = std::move(handler);
}

void CeguiApp::SetRecordPauseHandler(RecordPauseHandler handler)
{
    onRecordPause_ = std::move(handler);
}

void CeguiApp::SetRecordStopHandler(RecordStopHandler handler)
{
    onRecordStop_ = std::move(handler);
}

void CeguiApp::SetRecordPlayHandler(RecordPlayHandler handler)
{
    onRecordPlay_ = std::move(handler);
}

void CeguiApp::UpdateRecordButtonsState(bool recording, bool paused, bool hasFile)
{
    if (recBtn_ != nullptr)
        recBtn_->setEnabled(!recording);

    if (recPauseBtn_ != nullptr)
    {
        recPauseBtn_->setEnabled(recording);
        if (paused)
            recPauseBtn_->setText("Resume");
        else
            recPauseBtn_->setText("[colour='FFFFCC00']Pause");
    }

    if (recStopBtn_ != nullptr)
        recStopBtn_->setEnabled(recording);

    if (recPlayBtn_ != nullptr)
        recPlayBtn_->setEnabled(!recording && hasFile);
}

bool CeguiApp::OnRecordClicked(const CEGUI::EventArgs&)
{
    if (onRecord_)
        onRecord_();
    return true;
}

bool CeguiApp::OnRecordPauseClicked(const CEGUI::EventArgs&)
{
    if (onRecordPause_)
        onRecordPause_();
    return true;
}

bool CeguiApp::OnRecordStopClicked(const CEGUI::EventArgs&)
{
    if (onRecordStop_)
        onRecordStop_();
    return true;
}

bool CeguiApp::OnRecordPlayClicked(const CEGUI::EventArgs&)
{
    if (onRecordPlay_)
        onRecordPlay_();
    return true;
}

void CeguiApp::SetAttackerNameChangedHandler(NameChangedHandler handler)
{
    onAttackerNameChanged_ = std::move(handler);
}

void CeguiApp::SetDefenderNameChangedHandler(NameChangedHandler handler)
{
    onDefenderNameChanged_ = std::move(handler);
}

void CeguiApp::SetAttackerName(const std::string& name)
{
    if (attackerNameEdit_ != nullptr)
        attackerNameEdit_->setText(name);
}

void CeguiApp::SetDefenderName(const std::string& name)
{
    if (defenderNameEdit_ != nullptr)
        defenderNameEdit_->setText(name);
}

std::string CeguiApp::GetAttackerName() const
{
    if (attackerNameEdit_ != nullptr)
        return attackerNameEdit_->getText().c_str();
    return "Player 1";
}

std::string CeguiApp::GetDefenderName() const
{
    if (defenderNameEdit_ != nullptr)
        return defenderNameEdit_->getText().c_str();
    return "Player 2";
}

bool CeguiApp::OnHelpClicked(const CEGUI::EventArgs&)
{
    if (helpWindow_ != nullptr)
    {
        helpWindow_->setVisible(true);
        helpWindow_->activate();
    }
    return true;
}

bool CeguiApp::OnHelpCloseClicked(const CEGUI::EventArgs&)
{
    if (helpWindow_ != nullptr)
    {
        helpWindow_->setVisible(false);
    }
    return true;
}

void CeguiApp::SetViewSavedGamesHandler(ViewSavedGamesHandler handler)
{
    onViewSavedGames_ = std::move(handler);
}

bool CeguiApp::OnViewSavedClicked(const CEGUI::EventArgs&)
{
    if (onViewSavedGames_)
        onViewSavedGames_();
    return true;
}

bool CeguiApp::OnHistoryCloseClicked(const CEGUI::EventArgs&)
{
    if (historyWindow_ != nullptr)
    {
        historyWindow_->setVisible(false);
    }
    return true;
}

void CeguiApp::ShowHistoryWindow(const std::vector<GameHistoryEntry>& history)
{
    if (historyWindow_ == nullptr) return;

    CEGUI::Window* textWnd = historyWindow_->getChild("HistoryText");
    if (!textWnd) return;

    if (history.empty())
    {
        textWnd->setText("No completed games found in the database history.");
    }
    else
    {
        std::string text = "[colour='FFCC9900']COMPLETED GAMES HISTORY\n";
        text += "==================================================\n\n";
        for (const auto& entry : history)
        {
            text += "[colour='FFFFCC00']Date: [colour='FFFFFFFF']" + entry.date + "\n";
            text += "[colour='FFFFCC00']Variant: [colour='FFFFFFFF']" + entry.gameType + "\n";
            text += "[colour='FFFFCC00']Attacker: [colour='FFFFFFFF']" + entry.attacker + "\n";
            text += "[colour='FFFFCC00']Defender: [colour='FFFFFFFF']" + entry.defender + "\n";
            text += "[colour='FFFFCC00']Winner: [colour='FF00FF00']" + entry.winner + "\n";
            text += "--------------------------------------------------\n";
        }
        textWnd->setText(text);
    }

    historyWindow_->setVisible(true);
    historyWindow_->moveToFront();
}

bool CeguiApp::OnAttackerNameChanged(const CEGUI::EventArgs&)
{
    if (onAttackerNameChanged_)
        onAttackerNameChanged_(GetAttackerName());
    return true;
}

bool CeguiApp::OnDefenderNameChanged(const CEGUI::EventArgs&)
{
    if (onDefenderNameChanged_)
        onDefenderNameChanged_(GetDefenderName());
    return true;
}

bool CeguiApp::IsKeyboardCaptured() const
{
    if (!initialized_)
        return false;
    if (attackerNameEdit_ != nullptr && attackerNameEdit_->isActive())
        return true;
    if (defenderNameEdit_ != nullptr && defenderNameEdit_->isActive())
        return true;
    return false;
}

void CeguiApp::BeginFrame(const float deltaSeconds)
{
    if (!initialized_)
        return;

    CEGUI::System::getSingleton().injectTimePulse(deltaSeconds);
}

bool CeguiApp::InjectInput()
{
    if (!initialized_)
        return false;

    CEGUI::GUIContext& guiContext = CEGUI::System::getSingleton().getDefaultGUIContext();
    const Vector2 mouse = GetMousePosition();
    guiContext.injectMousePosition(mouse.x, mouse.y);

    bool consumed = false;

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        consumed |= guiContext.injectMouseButtonDown(CEGUI::LeftButton);
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        consumed |= guiContext.injectMouseButtonUp(CEGUI::LeftButton);
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        consumed |= guiContext.injectMouseButtonDown(CEGUI::RightButton);
    if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
        consumed |= guiContext.injectMouseButtonUp(CEGUI::RightButton);

    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f)
        consumed |= guiContext.injectMouseWheelChange(wheel);

    for (int key = KEY_SPACE; key <= KEY_KB_MENU; ++key)
    {
        if (IsKeyPressed(key))
            consumed |= guiContext.injectKeyDown(RaylibKeyToCegui(key));
        if (IsKeyReleased(key))
            consumed |= guiContext.injectKeyUp(RaylibKeyToCegui(key));
    }

    int codepoint = GetCharPressed();
    while (codepoint > 0)
    {
        consumed |= guiContext.injectChar(static_cast<CEGUI::utf32>(codepoint));
        codepoint = GetCharPressed();
    }

    return consumed;
}

#include "epoxy/gl.h"

void CeguiApp::Render()
{
    if (!initialized_)
        return;

    rlDrawRenderBatchActive();

    // Backup OpenGL states
    GLint last_program; glGetIntegerv(GL_CURRENT_PROGRAM, &last_program);
    GLint last_vao; glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &last_vao);
    GLint last_vbo; glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &last_vbo);
    GLint last_active_texture; glGetIntegerv(GL_ACTIVE_TEXTURE, &last_active_texture);
    GLint last_texture; glGetIntegerv(GL_TEXTURE_BINDING_2D, &last_texture);
    GLboolean last_enable_scissor_test = glIsEnabled(GL_SCISSOR_TEST);
    GLint last_scissor_box[4]; glGetIntegerv(GL_SCISSOR_BOX, last_scissor_box);
    GLboolean last_enable_depth_test = glIsEnabled(GL_DEPTH_TEST);
    GLboolean last_enable_blend = glIsEnabled(GL_BLEND);
    GLint last_blend_src_rgb; glGetIntegerv(GL_BLEND_SRC_RGB, &last_blend_src_rgb);
    GLint last_blend_dst_rgb; glGetIntegerv(GL_BLEND_DST_RGB, &last_blend_dst_rgb);
    GLint last_blend_src_alpha; glGetIntegerv(GL_BLEND_SRC_ALPHA, &last_blend_src_alpha);
    GLint last_blend_dst_alpha; glGetIntegerv(GL_BLEND_DST_ALPHA, &last_blend_dst_alpha);
    GLint last_blend_equation_rgb; glGetIntegerv(GL_BLEND_EQUATION_RGB, &last_blend_equation_rgb);
    GLint last_blend_equation_alpha; glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &last_blend_equation_alpha);
    GLint last_viewport[4]; glGetIntegerv(GL_VIEWPORT, last_viewport);

    // Call CEGUI render
    CEGUI::System::getSingleton().renderAllGUIContexts();

    // Restore OpenGL states
    glUseProgram(last_program);
    glBindVertexArray(last_vao);
    glBindBuffer(GL_ARRAY_BUFFER, last_vbo);
    glActiveTexture(last_active_texture);
    glBindTexture(GL_TEXTURE_2D, last_texture);
    if (last_enable_scissor_test) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
    glScissor(last_scissor_box[0], last_scissor_box[1], last_scissor_box[2], last_scissor_box[3]);
    if (last_enable_depth_test) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (last_enable_blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    glBlendFuncSeparate(last_blend_src_rgb, last_blend_dst_rgb, last_blend_src_alpha, last_blend_dst_alpha);
    glBlendEquationSeparate(last_blend_equation_rgb, last_blend_equation_alpha);
    glViewport(last_viewport[0], last_viewport[1], last_viewport[2], last_viewport[3]);
}

void CeguiApp::SetImportHandler(std::function<void()> handler) { onImport_ = std::move(handler); }
void CeguiApp::SetExportHandler(std::function<void()> handler) { onExport_ = std::move(handler); }
void CeguiApp::SetReplayFirstHandler(std::function<void()> handler) { onReplayFirst_ = std::move(handler); }
void CeguiApp::SetReplayPrevHandler(std::function<void()> handler) { onReplayPrev_ = std::move(handler); }
void CeguiApp::SetReplayNextHandler(std::function<void()> handler) { onReplayNext_ = std::move(handler); }
void CeguiApp::SetReplayLastHandler(std::function<void()> handler) { onReplayLast_ = std::move(handler); }
void CeguiApp::SetReplayExitHandler(std::function<void()> handler) { onReplayExit_ = std::move(handler); }

void CeguiApp::SetReplayModeActive(bool active)
{
    if (gameplayContainer_) gameplayContainer_->setVisible(!active);
    if (replayContainer_) replayContainer_->setVisible(active);
}

void CeguiApp::SetReplayStatusText(const std::string& text)
{
    if (replayStatusText_) replayStatusText_->setText(text);
}

void CeguiApp::SetReplayNavigationEnabled(bool prevEnabled, bool nextEnabled)
{
    if (replayFirstBtn_) replayFirstBtn_->setEnabled(prevEnabled);
    if (replayPrevBtn_) replayPrevBtn_->setEnabled(prevEnabled);
    if (replayNextBtn_) replayNextBtn_->setEnabled(nextEnabled);
    if (replayLastBtn_) replayLastBtn_->setEnabled(nextEnabled);
}

bool CeguiApp::OnImportClicked(const CEGUI::EventArgs&)
{
    if (onImport_) onImport_();
    return true;
}

bool CeguiApp::OnExportClicked(const CEGUI::EventArgs&)
{
    if (onExport_) onExport_();
    return true;
}

bool CeguiApp::OnReplayFirstClicked(const CEGUI::EventArgs&)
{
    if (onReplayFirst_) onReplayFirst_();
    return true;
}

bool CeguiApp::OnReplayPrevClicked(const CEGUI::EventArgs&)
{
    if (onReplayPrev_) onReplayPrev_();
    return true;
}

bool CeguiApp::OnReplayNextClicked(const CEGUI::EventArgs&)
{
    if (onReplayNext_) onReplayNext_();
    return true;
}

bool CeguiApp::OnReplayLastClicked(const CEGUI::EventArgs&)
{
    if (onReplayLast_) onReplayLast_();
    return true;
}

bool CeguiApp::OnReplayExitClicked(const CEGUI::EventArgs&)
{
    if (onReplayExit_) onReplayExit_();
    return true;
}
