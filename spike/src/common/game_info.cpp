// Identidade do spike para o runtime do SDK. Campos conferidos no
// template atual do XboxXBE-Recomp (app::GameInfo); hooks nulos nesta
// etapa, painel F10 do proprio SDK ligado.
#include "app/app.h"
#include "app/panel.h"
#include "game_names.h"

const app::GameInfo app::kGame = {
    .title = L"" GAME_TITLE " - spike",
    .short_title = L"" GAME_TITLE " - spike",
    .name = L"" GAME_EXE,
    .log = GAME_EXE,
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Coloque o jogo em assets: a imagem do disco (.iso) ou "
               GAME_XBE " com as pastas ao lado.",
    .images = {{GAME_XBE, GAME_EXE}},
    .options = {},
    .load = nullptr,
    .save = nullptr,
    .init = nullptr,
    .loaded = nullptr,
    .window = nullptr,
    .message = app::panel::Message,
    .ui = app::panel::Draw,
    .pad = app::panel::Pad,
    .rumble = nullptr,
    .font = nullptr,
    .picture_font = nullptr,
    .title_frame_rate = true,
    .keyboard = false,
};
