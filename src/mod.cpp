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

// Hook na função que o jogo chama quando um golpe acerta o escudo do Link
DEFINE_HOOK(daAlink_c::procGuardSlipInit, GuardSlipInit);

static HookAction on_guard_slip_pre(ModContext*, void* args, void*, void*) {
    if (g_parry_window_active && g_guard_frames <= PARRY_WINDOW_FRAMES) {
        g_parry_hits++;
        if (g_parry_hits >= PARRY_REQUIRED_HITS) {
            // Reseta os contadores e agenda o ataque automático imediato
            g_parry_window_active = false;
            g_parry_hits = 0;
            g_trigger_auto_attack = true;

            // Cancela o recuo/atordoamento do escudo (retorno 0 = golpe defendido sem recuo)
            mods::set_return<int>(args, 0);
            return HOOK_RETURN;
        }
    }
    return HOOK_CONTINUE;
}

extern "C" {
MOD_EXPORT ModResult mod_initialize(ModError*) {
    ModResult res = mods::hook::add_pre<GuardSlipInit>(on_guard_slip_pre);
    if (res != MOD_OK) {
        mods::log::error("Falha ao registrar hook em daAlink_c::procGuardSlipInit");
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

    // Dispara o ataque de punição automaticamente após o parry bem-sucedido
    if (g_trigger_auto_attack) {
        g_trigger_auto_attack = false;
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
                // Passou dos 45 frames segurando o escudo: fecha a janela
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
