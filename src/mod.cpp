#include "mods/service.hpp"
#include "mods/svc/hook.hpp"
#include "mods/svc/log.hpp"

// Headers do jogador (Link)
#include "d/actor/d_a_alink.h"

DEFINE_MOD();

IMPORT_SERVICE(LogService, svc_log);
IMPORT_SERVICE(HookService, svc_hook);

// Configurações do seu Parry
static constexpr int PARRY_WINDOW_FRAMES = 45; // Janela de abertura em frames
static constexpr int PARRY_REQUIRED_HITS = 1;  // Apenas 1 acerto para liberar punição

static int g_guard_frames = 0;
static int g_parry_hits = 0;
static bool g_is_guarding = false;
static bool g_punish_ready = false;

extern "C" {
MOD_EXPORT ModResult mod_initialize(ModError*) {
    mods::log::info("Parry Customizado (45f / 1 hit) carregado!");
    return MOD_OK;
}

MOD_EXPORT ModResult mod_update(ModError*) {
    daAlink_c* link = dComIfGp_getLinkPlayer();
    if (!link) {
        return MOD_OK;
    }

    // Verifica se o Link está em estado de defesa com o escudo
    if (link->checkGuardAction()) {
        if (!g_is_guarding) {
            g_is_guarding = true;
            g_guard_frames = 0;
        } else {
            g_guard_frames++;
        }
    } else {
        g_is_guarding = false;
        g_guard_frames = 0;
    }

    return MOD_OK;
}

MOD_EXPORT ModResult mod_shutdown(ModError*) {
    return MOD_OK;
}
}
