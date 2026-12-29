#include "controleur.h"

#include <math.h>
#include <stdlib.h>

#define FACTEUR_RAPPEL 0.1
#define PERTURBATION_MIN 5.0
#define PERTURBATION_AMPLITUDE 5.0

static double alea_uniforme(Capteur *c)
{
    c->etat_alea = c->etat_alea * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)(c->etat_alea >> 11) / 9007199254740992.0;
}

Capteur *capteur_creer(Config *config)
{
    Capteur *c;
    unsigned int graine;
    int i;

    c = malloc(sizeof(Capteur));
    if (c == NULL) {
        return NULL;
    }
    c->mode = config->capteur_mode;
    c->valeur_fixe = config->temperature_fixe;
    c->centre = (config->seuil_min + config->seuil_max) / 2.0;
    c->valeur = c->centre;
    c->pas = config->capteur_pas;
    c->perturbation = config->capteur_perturbation;
    if (config->graine != 0) {
        graine = config->graine;
    } else {
        graine = (unsigned int)time(NULL);
    }
    c->etat_alea = (uint64_t)graine * 0x9E3779B97F4A7C15ULL + 0x1234567ULL;
    for (i = 0; i < 4; i++) {
        alea_uniforme(c);
    }
    return c;
}

void capteur_definir_fixe(Capteur *capteur, double temperature)
{
    capteur->mode = CAPTEUR_FIXE;
    capteur->valeur_fixe = temperature;
}

double capteur_lire(Capteur *capteur)
{
    double v;
    double signe;

    if (capteur->mode == CAPTEUR_FIXE) {
        v = capteur->valeur_fixe;
    } else {
        capteur->valeur = capteur->valeur + FACTEUR_RAPPEL * (capteur->centre - capteur->valeur)
                          + (2.0 * alea_uniforme(capteur) - 1.0) * capteur->pas;
        if (alea_uniforme(capteur) * 100.0 < capteur->perturbation) {
            if (alea_uniforme(capteur) < 0.5) {
                signe = -1.0;
            } else {
                signe = 1.0;
            }
            capteur->valeur = capteur->valeur
                              + signe * (PERTURBATION_MIN + PERTURBATION_AMPLITUDE * alea_uniforme(capteur));
        }
        if (capteur->valeur < TEMPERATURE_ABSOLUE_MIN) {
            capteur->valeur = TEMPERATURE_ABSOLUE_MIN;
        }
        if (capteur->valeur > TEMPERATURE_ABSOLUE_MAX) {
            capteur->valeur = TEMPERATURE_ABSOLUE_MAX;
        }
        v = capteur->valeur;
    }
    return floor(v * 100.0 + 0.5) / 100.0;
}

void capteur_detruire(Capteur *capteur)
{
    free(capteur);
}

void horloge_init_reelle(Horloge *h)
{
    h->virtuelle = 0;
    h->instant = 0;
}

void horloge_init_virtuelle(Horloge *h, time_t debut)
{
    h->virtuelle = 1;
    h->instant = debut;
}

time_t horloge_lire(Horloge *h)
{
    if (h->virtuelle) {
        return h->instant;
    }
    return time(NULL);
}

void horloge_avancer(Horloge *h, int secondes)
{
    if (h->virtuelle) {
        h->instant = h->instant + (time_t)secondes;
    }
}

time_t minuit_aujourdhui(void)
{
    time_t maintenant;
    struct tm t;

    maintenant = time(NULL);
    if (localtime_r(&maintenant, &t) == NULL) {
        return maintenant;
    }
    t.tm_hour = 0;
    t.tm_min = 0;
    t.tm_sec = 0;
    t.tm_isdst = -1;
    return mktime(&t);
}
