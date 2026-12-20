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
static constexpr int PARRY_WINDOW_FRAMES = 45; // Janela de 45 frames no ataque de escudo
static constexpr int PARRY_REQUIRED_HITS = 1;  // 1 acerto/choque para executar o Saque Mortal

// Tipo de golpe finalizador correspondente ao Saque Mortal (Mortal Draw)
static constexpr int CUT_FINISH_MORTAL_DRAW = 4;

static int g_shield_attack_frames = 0;
static int g_parry_hits = 0;
static bool g_in_shield_attack = false;
static bool g_parry_triggered = false;
static bool g_punish_invincible = false;

// Hook 1: golpe recebido no escudo durante o ataque de escudo
DEFINE_HOOK(&daAlink_c::procGuardSlipInit, GuardSlipInit);

// Hook 2: golpe direto recebido enquanto executa o ataque de escudo na janela de parry
DEFINE_HOOK(&daAlink_c::procDamageInit, DamageInit);

static void register_parry_hit() {
    if (g_in_shield_attack && g_shield_attack_frames <= PARRY_WINDOW_FRAMES) {
        g_parry_hits++;
        if (g_parry_hits >= PARRY_REQUIRED_HITS) {
            g_parry_triggered = true;
        }
    }
}

static HookAction on_guard_slip_pre(ModContext*, void*, void*, void*) {
    register_parry_hit();
    return HOOK_CONTINUE;
}

static HookAction on_damage_pre(ModContext*, void*, void*, void*) {
    register_parry_hit();
    return HOOK_CONTINUE;
}

extern "C" {
MOD_EXPORT ModResult mod_initialize(ModError*) {
    if (mods::hook::add_pre<GuardSlipInit>(on_guard_slip_pre) != MOD_OK) {
        mods::log::error("Falha ao registrar hook em procGuardSlipInit");
        return MOD_ERROR;
    }

    if (mods::hook::add_pre<DamageInit>(on_damage_pre) != MOD_OK) {
        mods::log::error("Falha ao registrar hook em procDamageInit");
        return MOD_ERROR;
    }

    mods::log::info("Shield Attack -> Mortal Draw Parry (45f / 1-Hit + Invencibilidade) carregado!");
    return MOD_OK;
}

MOD_EXPORT ModResult mod_update(ModError*) {
    daAlink_c* link = daAlink_getAlinkActorClass();
    if (!link) {
        return MOD_OK;
    }

    // Mantém o Link invencível enquanto executa o Saque Mortal de punição
    if (g_punish_invincible) {
        if (link->mProcID == daAlink_c::PROC_CUT_FINISH) {
            link->mDamageTimer = 30;
        } else {
            link->mDamageTimer = 0;
            g_punish_invincible = false;
        }
    }

    // Verifica se o Link está executando o golpe de escudo (Shield Attack)
    bool is_shield_attacking = (link->mProcID == daAlink_c::PROC_GUARD_ATTACK);

    if (is_shield_attacking) {
        if (!g_in_shield_attack) {
            // Iniciou o ataque de escudo: abre a janela de 45 frames
            g_in_shield_attack = true;
            g_shield_attack_frames = 0;
            g_parry_hits = 0;
            g_parry_triggered = false;
        } else {
            g_shield_attack_frames++;
        }

        // Verifica se o golpe de escudo acertou/chocou com o oponente na janela de 45 frames
        if (g_shield_attack_frames <= PARRY_WINDOW_FRAMES && link->mGuardAtCps.ChkAtHit()) {
            register_parry_hit();
        }

        // Dispara o Saque Mortal com invencibilidade
        if (g_parry_triggered) {
            g_parry_triggered = false;
            g_in_shield_attack = false;
            g_parry_hits = 0;

            link->mNormalSpeed = 0.0f;
            link->mDamageTimer = 30;
            g_punish_invincible = true;

            // Equipa a espada caso esteja embainhada e executa o Saque Mortal
            link->swordEquip(1);
            link->procCutFinishInit(CUT_FINISH_MORTAL_DRAW);
            return MOD_OK;
        }
    } else {
        g_in_shield_attack = false;
        g_shield_attack_frames = 0;
        g_parry_hits = 0;
        g_parry_triggered = false;
    }

    return MOD_OK;
}

MOD_EXPORT ModResult mod_shutdown(ModError*) {
    return MOD_OK;
}
}
