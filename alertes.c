#include "controleur.h"

#include <stdio.h>
#include <string.h>

#define EPSILON 1e-9

void etat_init(EtatControleur *etat)
{
    etat->consecutives = 0;
    etat->alerte_active = 0;
    etat->niveau_courant = NIVEAU_AUCUN;
    horloge_init_reelle(&etat->horloge);
}

double alertes_ecart(Config *config, double temperature)
{
    if (temperature > config->seuil_max) {
        return temperature - config->seuil_max;
    }
    if (temperature < config->seuil_min) {
        return config->seuil_min - temperature;
    }
    return 0.0;
}

NiveauAlerte alertes_niveau_brut(Config *config, double temperature)
{
    double ecart;

    ecart = alertes_ecart(config, temperature);
    if (ecart <= 0.0) {
        return NIVEAU_AUCUN;
    }
    if (ecart <= config->ecart_niveau1 + EPSILON) {
        return NIVEAU_1;
    }
    if (ecart <= config->ecart_niveau2 + EPSILON) {
        return NIVEAU_2;
    }
    return NIVEAU_3;
}

int alertes_dans_zone_retour(Config *config, double temperature)
{
    if (temperature >= config->seuil_min + config->hysteresis - EPSILON &&
        temperature <= config->seuil_max - config->hysteresis + EPSILON) {
        return 1;
    }
    return 0;
}

void alertes_evaluer(Config *config, EtatControleur *etat, Mesure *mesure)
{
    mesure->niveau_brut = alertes_niveau_brut(config, mesure->temperature);
    mesure->niveau = NIVEAU_AUCUN;
    mesure->debut_alerte = 0;
    mesure->fin_alerte = 0;

    if (etat->alerte_active == 0) {
        if (mesure->niveau_brut == NIVEAU_AUCUN) {
            etat->consecutives = 0;
            mesure->etat = ETAT_NORMAL;
        } else {
            etat->consecutives++;
            if (etat->consecutives >= config->alertes_consecutives ||
                (config->critique_immediat && mesure->niveau_brut == NIVEAU_3)) {
                etat->alerte_active = 1;
                mesure->etat = ETAT_ALERTE;
                mesure->niveau = mesure->niveau_brut;
                mesure->debut_alerte = 1;
            } else {
                mesure->etat = ETAT_SURVEILLANCE;
            }
        }
    } else if (mesure->niveau_brut != NIVEAU_AUCUN) {
        etat->consecutives++;
        mesure->etat = ETAT_ALERTE;
        mesure->niveau = mesure->niveau_brut;
    } else if (alertes_dans_zone_retour(config, mesure->temperature)) {
        etat->alerte_active = 0;
        etat->consecutives = 0;
        mesure->etat = ETAT_NORMAL;
        mesure->fin_alerte = 1;
    } else {
        etat->consecutives = 0;
        mesure->etat = ETAT_ALERTE_MAINTENUE;
        mesure->niveau = NIVEAU_1;
    }
    etat->niveau_courant = mesure->niveau;
    mesure->consecutives = etat->consecutives;
}

char *alertes_nom_niveau(NiveauAlerte niveau)
{
    if (niveau == NIVEAU_1) {
        return "AVERTISSEMENT (niveau 1)";
    }
    if (niveau == NIVEAU_2) {
        return "ALERTE MODÉRÉE (niveau 2)";
    }
    if (niveau == NIVEAU_3) {
        return "ALERTE CRITIQUE (niveau 3)";
    }
    return "AUCUNE ALERTE";
}

char *alertes_nom_etat(EtatMesure etat)
{
    if (etat == ETAT_SURVEILLANCE) {
        return "SURVEILLANCE";
    }
    if (etat == ETAT_ALERTE) {
        return "ALERTE";
    }
    if (etat == ETAT_ALERTE_MAINTENUE) {
        return "ALERTE_MAINTENUE";
    }
    return "NORMAL";
}

void alertes_message(Config *config, Mesure *mesure, char *tampon, size_t taille)
{
    int haute;
    double ecart;
    char *mot;
    char *prefixe;
    char *position;
    char *nom_seuil;
    double valeur_seuil;

    haute = 0;
    if (mesure->temperature > config->seuil_max) {
        haute = 1;
    }
    ecart = alertes_ecart(config, mesure->temperature);
    if (haute) {
        mot = "haute";
        position = "au-dessus de";
        nom_seuil = "seuil_max";
        valeur_seuil = config->seuil_max;
    } else {
        mot = "basse";
        position = "sous";
        nom_seuil = "seuil_min";
        valeur_seuil = config->seuil_min;
    }

    if (mesure->etat == ETAT_SURVEILLANCE) {
        snprintf(tampon, taille,
                 "Hors plage (%d/%d) : température trop %s (écart %.2f °C), alerte non confirmée",
                 mesure->consecutives, config->alertes_consecutives, mot, ecart);
    } else if (mesure->etat == ETAT_ALERTE) {
        if (mesure->debut_alerte) {
            prefixe = "NOUVELLE ALERTE - ";
        } else {
            prefixe = "ALERTE EN COURS - ";
        }
        snprintf(tampon, taille, "%s%s : température trop %s, %.2f °C %s %s (%.1f °C)", prefixe,
                 alertes_nom_niveau(mesure->niveau), mot, ecart, position, nom_seuil, valeur_seuil);
    } else if (mesure->etat == ETAT_ALERTE_MAINTENUE) {
        if (mesure->temperature > (config->seuil_min + config->seuil_max) / 2.0) {
            snprintf(tampon, taille,
                     "Alerte maintenue (hystérésis) : dans la plage, mais doit repasser sous %.2f °C",
                     config->seuil_max - config->hysteresis);
        } else {
            snprintf(tampon, taille,
                     "Alerte maintenue (hystérésis) : dans la plage, mais doit remonter à %.2f °C",
                     config->seuil_min + config->hysteresis);
        }
    } else {
        if (mesure->fin_alerte) {
            snprintf(tampon, taille, "FIN D'ALERTE : retour à la normale");
        } else {
            snprintf(tampon, taille, "Température normale (plage %.1f à %.1f °C)", config->seuil_min,
                     config->seuil_max);
        }
    }
}
