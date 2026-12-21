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
static constexpr int PARRY_WINDOW_FRAMES = 45; // Janela de 45 frames durante o golpe de escudo
static constexpr int PARRY_REQUIRED_HITS = 1;  // 1 choque com ataque inimigo para punir

// Tipo de golpe finalizador correspondente ao Saque Mortal (Mortal Draw)
static constexpr int CUT_FINISH_MORTAL_DRAW = 4;

static int g_shield_attack_frames = 0;
static int g_parry_hits = 0;
static bool g_in_shield_attack = false;
static bool g_parry_triggered = false;
static bool g_punish_invincible = false;

// Hook raiz de qualquer colisão de ataque recebida pelo Link
DEFINE_HOOK(&daAlink_c::tgHitCallback, TgHitCallback);

static void register_incoming_attack() {
    if (g_in_shield_attack && g_shield_attack_frames <= PARRY_WINDOW_FRAMES) {
        g_parry_hits++;
        if (g_parry_hits >= PARRY_REQUIRED_HITS) {
            g_parry_triggered = true;
        }
    }
}

static HookAction on_tg_hit_pre(ModContext*, void*, void*, void*) {
    register_incoming_attack();
    return HOOK_CONTINUE;
}

extern "C" {
MOD_EXPORT ModResult mod_initialize(ModError*) {
    if (mods::hook::add_pre<TgHitCallback>(on_tg_hit_pre) != MOD_OK) {
        mods::log::error("Falha ao registrar hook em tgHitCallback");
        return MOD_ERROR;
    }

    mods::log::info("Shield Attack Clash -> Saque Mortal (45f / 1-Hit + Invencibilidade) carregado!");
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
            g_in_shield_attack = true;
            g_shield_attack_frames = 0;
            g_parry_hits = 0;
            g_parry_triggered = false;
        } else {
            g_shield_attack_frames++;
        }

        // Também detecta choque (clash) se o golpe de escudo atingir um alvo que está com ataque ativo
        if (g_shield_attack_frames <= PARRY_WINDOW_FRAMES && link->mGuardAtCps.ChkAtHit()) {
            dCcD_GObjInf* hitObj = link->mGuardAtCps.GetAtHitGObj();
            if (hitObj != NULL && hitObj->ChkAtSet()) {
                register_incoming_attack();
            }
        }

        // Dispara o Saque Mortal com invencibilidade no instante do parry
        if (g_parry_triggered) {
            g_parry_triggered = false;
            g_in_shield_attack = false;
            g_parry_hits = 0;

            link->mNormalSpeed = 0.0f;
            link->mDamageTimer = 30;
            g_punish_invincible = true;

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

