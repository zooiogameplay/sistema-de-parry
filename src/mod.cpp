#include "mods/service.hpp"
#include "mods/svc/hook.hpp"
#include "mods/svc/log.hpp"

// Game includes
#include "d/actor/d_a_alink.h"
#include "d/d_com_inf_game.h"

DEFINE_MOD();

IMPORT_SERVICE(LogService, svc_log);
IMPORT_SERVICE(HookService, svc_hook);

// Configurações do Parry
static constexpr int PARRY_WINDOW_FRAMES = 45; // Janela de abertura de 45 frames
static constexpr int PARRY_REQUIRED_HITS = 1;  // 1 acerto para executar o ataque

static int g_guard_frames = 0;
static int g_parry_hits = 0;
static bool g_was_guarding = false;
static bool g_parry_window_active = false;
static bool g_trigger_auto_attack = false;

// Hook com '&' na função de impacto no escudo
DEFINE_HOOK(&daAlink_c::procGuardSlipInit, GuardSlipInit);

static HookAction on_guard_slip_pre(ModContext*, void*, void*, void*) {
    if (g_parry_window_active && g_guard_frames <= PARRY_WINDOW_FRAMES) {
        g_parry_hits++;
        if (g_parry_hits >= PARRY_REQUIRED_HITS) {
            g_parry_window_active = false;
            g_parry_hits = 0;
            g_trigger_auto_attack = true;
        }
    }
    return HOOK_CONTINUE;
}

extern "C" {
MOD_EXPORT ModResult mod_initialize(ModError*) {
    ModResult res = mods::hook::add_pre<GuardSlipInit>(on_guard_slip_pre);
    if (res != MOD_OK) {
        mods::log::error("Falha ao registrar hook em procGuardSlipInit");
        return res;
    }

    mods::log::info("Parry 45f / 1-Hit Auto-Attack inicializado!");
    return MOD_OK;
}

MOD_EXPORT ModResult mod_update(ModError*) {
    daAlink_c* link = static_cast<daAlink_c*>(dComIfGp_getLinkPlayer());
    if (!link) {
        return MOD_OK;
    }

    // Cancela o recuo e dispara o ataque de punição automaticamente
    if (g_trigger_auto_attack) {
        g_trigger_auto_attack = false;
        link->mNormalSpeed = 0.0f;
        link->procGuardAttackInit();
        return MOD_OK;
    }

    bool is_guarding = link->checkPlayerGuard();

    if (is_guarding) {
        if (!g_was_guarding) {
            // Acabou de levantar o escudo: abre a janela de 45 frames
            g_was_guarding = true;
            g_parry_window_active = true;
            g_guard_frames = 0;
            g_parry_hits = 0;
        } else if (g_parry_window_active) {
            g_guard_frames++;
            if (g_guard_frames > PARRY_WINDOW_FRAMES) {
                g_parry_window_active = false;
            }
        }
    } else {
        // Soltou o escudo: reseta para o próximo parry
        g_was_guarding = false;
        g_parry_window_active = false;
        g_guard_frames = 0;
        g_parry_hits = 0;
    }

    return MOD_OK;
}

MOD_EXPORT ModResult mod_shutdown(ModError*) {
    return MOD_OK;
}
}
