#include "controleur.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    CLE_OK,
    CLE_INCONNUE,
    CLE_VALEUR_INVALIDE
} ResultatCle;

void config_defaut(Config *config)
{
    config->seuil_min = 18.0;
    config->seuil_max = 26.0;
    config->intervalle_mesure = 300;
    config->alertes_consecutives = 3;
    config->hysteresis = 1.0;
    config->ecart_niveau1 = 2.0;
    config->ecart_niveau2 = 5.0;
    config->critique_immediat = 0;
    config->capteur_mode = CAPTEUR_ALEATOIRE;
    config->temperature_fixe = 22.0;
    config->capteur_pas = 1.0;
    config->capteur_perturbation = 1.5;
    config->graine = 0;
}

static int dans_intervalle(double v, double bas, double haut)
{
    if (v >= bas && v <= haut) {
        return 1;
    }
    return 0;
}

int config_valider(Config *config, char *erreur, size_t taille)
{
    if (!dans_intervalle(config->seuil_min, TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX)) {
        snprintf(erreur, taille, "seuil_min (%.2f) hors de l'intervalle autorisé [%.0f ; %.0f] °C",
                 config->seuil_min, TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX);
        return 0;
    }
    if (!dans_intervalle(config->seuil_max, TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX)) {
        snprintf(erreur, taille, "seuil_max (%.2f) hors de l'intervalle autorisé [%.0f ; %.0f] °C",
                 config->seuil_max, TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX);
        return 0;
    }
    if (config->seuil_min >= config->seuil_max) {
        snprintf(erreur, taille,
                 "seuils incohérents : seuil_min (%.2f) doit être strictement inférieur à seuil_max (%.2f)",
                 config->seuil_min, config->seuil_max);
        return 0;
    }
    if (config->intervalle_mesure < 1 || config->intervalle_mesure > 86400) {
        snprintf(erreur, taille, "intervalle_mesure (%d) doit être compris entre 1 et 86400 secondes",
                 config->intervalle_mesure);
        return 0;
    }
    if (config->alertes_consecutives < 1 || config->alertes_consecutives > 100) {
        snprintf(erreur, taille, "alertes_consecutives (%d) doit être compris entre 1 et 100",
                 config->alertes_consecutives);
        return 0;
    }
    if (config->hysteresis < 0.0 || 2.0 * config->hysteresis >= config->seuil_max - config->seuil_min) {
        snprintf(erreur, taille,
                 "hysteresis (%.2f) doit être >= 0 et inférieure à la moitié de la plage (seuil_max - seuil_min) / 2 = %.2f",
                 config->hysteresis, (config->seuil_max - config->seuil_min) / 2.0);
        return 0;
    }
    if (config->ecart_niveau1 <= 0.0) {
        snprintf(erreur, taille, "ecart_niveau1 (%.2f) doit être > 0", config->ecart_niveau1);
        return 0;
    }
    if (config->ecart_niveau2 <= config->ecart_niveau1) {
        snprintf(erreur, taille,
                 "ecart_niveau2 (%.2f) doit être strictement supérieur à ecart_niveau1 (%.2f)",
                 config->ecart_niveau2, config->ecart_niveau1);
        return 0;
    }
    if (config->critique_immediat != 0 && config->critique_immediat != 1) {
        snprintf(erreur, taille, "critique_immediat (%d) doit valoir 0 ou 1", config->critique_immediat);
        return 0;
    }
    if (!dans_intervalle(config->temperature_fixe, TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX)) {
        snprintf(erreur, taille, "temperature_fixe (%.2f) hors de l'intervalle autorisé [%.0f ; %.0f] °C",
                 config->temperature_fixe, TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX);
        return 0;
    }
    if (config->capteur_pas <= 0.0 || config->capteur_pas > 20.0) {
        snprintf(erreur, taille, "capteur_pas (%.2f) doit être dans ]0 ; 20]", config->capteur_pas);
        return 0;
    }
    if (!dans_intervalle(config->capteur_perturbation, 0.0, 100.0)) {
        snprintf(erreur, taille, "capteur_perturbation (%.2f) doit être un pourcentage dans [0 ; 100]",
                 config->capteur_perturbation);
        return 0;
    }
    return 1;
}

static int lire_reel(char *texte, double *valeur)
{
    char *fin = NULL;
    double v;

    errno = 0;
    v = strtod(texte, &fin);
    if (fin == texte || *fin != '\0' || errno == ERANGE || !isfinite(v)) {
        return 0;
    }
    *valeur = v;
    return 1;
}

static int lire_entier(char *texte, long long *valeur)
{
    char *fin = NULL;
    long long v;

    errno = 0;
    v = strtoll(texte, &fin, 10);
    if (fin == texte || *fin != '\0' || errno == ERANGE) {
        return 0;
    }
    *valeur = v;
    return 1;
}

static ResultatCle appliquer_cle(Config *config, char *cle, char *valeur, char **attendu)
{
    double reel = 0.0;
    long long entier = 0;

    if (strcmp(cle, "seuil_min") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->seuil_min = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "seuil_max") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->seuil_max = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "intervalle_mesure") == 0) {
        *attendu = "un nombre entier";
        if (!lire_entier(valeur, &entier) || entier < INT_MIN || entier > INT_MAX) {
            return CLE_VALEUR_INVALIDE;
        }
        config->intervalle_mesure = (int)entier;
        return CLE_OK;
    }
    if (strcmp(cle, "alertes_consecutives") == 0) {
        *attendu = "un nombre entier";
        if (!lire_entier(valeur, &entier) || entier < INT_MIN || entier > INT_MAX) {
            return CLE_VALEUR_INVALIDE;
        }
        config->alertes_consecutives = (int)entier;
        return CLE_OK;
    }
    if (strcmp(cle, "hysteresis") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->hysteresis = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "ecart_niveau1") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->ecart_niveau1 = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "ecart_niveau2") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->ecart_niveau2 = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "critique_immediat") == 0) {
        *attendu = "un nombre entier";
        if (!lire_entier(valeur, &entier) || entier < INT_MIN || entier > INT_MAX) {
            return CLE_VALEUR_INVALIDE;
        }
        config->critique_immediat = (int)entier;
        return CLE_OK;
    }
    if (strcmp(cle, "temperature_fixe") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->temperature_fixe = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "capteur_pas") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->capteur_pas = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "capteur_perturbation") == 0) {
        *attendu = "un nombre décimal (ex. 22.5)";
        if (!lire_reel(valeur, &reel)) {
            return CLE_VALEUR_INVALIDE;
        }
        config->capteur_perturbation = reel;
        return CLE_OK;
    }
    if (strcmp(cle, "capteur_mode") == 0) {
        *attendu = "aleatoire ou fixe";
        if (strcmp(valeur, "aleatoire") == 0) {
            config->capteur_mode = CAPTEUR_ALEATOIRE;
        } else if (strcmp(valeur, "fixe") == 0) {
            config->capteur_mode = CAPTEUR_FIXE;
        } else {
            return CLE_VALEUR_INVALIDE;
        }
        return CLE_OK;
    }
    if (strcmp(cle, "graine") == 0) {
        *attendu = "un entier positif ou nul (0 = graine basée sur l'heure)";
        if (!lire_entier(valeur, &entier) || entier < 0 || entier > (long long)UINT_MAX) {
            return CLE_VALEUR_INVALIDE;
        }
        config->graine = (unsigned int)entier;
        return CLE_OK;
    }
    return CLE_INCONNUE;
}

static char *epurer(char *texte)
{
    char *fin;

    while (*texte != '\0' && isspace((unsigned char)*texte)) {
        texte++;
    }
    fin = texte + strlen(texte);
    while (fin > texte && isspace((unsigned char)fin[-1])) {
        fin--;
    }
    *fin = '\0';
    return texte;
}

StatutConfig config_charger(char *chemin, Config *config, char *erreur, size_t taille)
{
    FILE *f;
    char ligne[TAILLE_LIGNE];
    char verdict[TAILLE_MESSAGE];
    int numero = 0;
    size_t longueur;
    char *diese;
    char *egal;
    char *cle;
    char *valeur;
    char *attendu;
    ResultatCle res;

    config_defaut(config);
    f = fopen(chemin, "r");
    if (f == NULL) {
        if (errno == ENOENT) {
            if (!config_ecrire(chemin, config)) {
                snprintf(erreur, taille, "impossible de créer '%s' : %s", chemin, strerror(errno));
                return CONFIG_ERREUR;
            }
            return CONFIG_CREEE;
        }
        snprintf(erreur, taille, "impossible d'ouvrir '%s' : %s", chemin, strerror(errno));
        return CONFIG_ERREUR;
    }

    while (fgets(ligne, sizeof ligne, f) != NULL) {
        numero++;
        attendu = "";
        longueur = strlen(ligne);
        if (longueur > 0 && ligne[longueur - 1] != '\n' && !feof(f)) {
            snprintf(erreur, taille, "%s, ligne %d : ligne trop longue (max %d caractères)",
                     chemin, numero, TAILLE_LIGNE - 2);
            fclose(f);
            return CONFIG_ERREUR;
        }
        diese = strchr(ligne, '#');
        if (diese != NULL) {
            *diese = '\0';
        }
        cle = epurer(ligne);
        if (*cle == '\0') {
            continue;
        }
        egal = strchr(cle, '=');
        if (egal == NULL) {
            snprintf(erreur, taille, "%s, ligne %d : format attendu « cle = valeur » (reçu : '%s')",
                     chemin, numero, cle);
            fclose(f);
            return CONFIG_ERREUR;
        }
        *egal = '\0';
        valeur = epurer(egal + 1);
        cle = epurer(cle);
        if (*cle == '\0' || *valeur == '\0') {
            snprintf(erreur, taille, "%s, ligne %d : clé ou valeur vide", chemin, numero);
            fclose(f);
            return CONFIG_ERREUR;
        }
        res = appliquer_cle(config, cle, valeur, &attendu);
        if (res == CLE_INCONNUE) {
            snprintf(erreur, taille, "%s, ligne %d : clé inconnue '%s'", chemin, numero, cle);
            fclose(f);
            return CONFIG_ERREUR;
        }
        if (res == CLE_VALEUR_INVALIDE) {
            snprintf(erreur, taille, "%s, ligne %d : valeur invalide pour '%s' : '%s' (attendu : %s)",
                     chemin, numero, cle, valeur, attendu);
            fclose(f);
            return CONFIG_ERREUR;
        }
    }
    if (ferror(f)) {
        snprintf(erreur, taille, "erreur de lecture de '%s'", chemin);
        fclose(f);
        return CONFIG_ERREUR;
    }
    fclose(f);

    if (!config_valider(config, verdict, sizeof verdict)) {
        snprintf(erreur, taille, "%s : %s", chemin, verdict);
        return CONFIG_ERREUR;
    }
    return CONFIG_OK;
}

int config_ecrire(char *chemin, Config *config)
{
    FILE *f;
    char *mode;
    int err;

    f = fopen(chemin, "w");
    if (f == NULL) {
        return 0;
    }
    if (config->capteur_mode == CAPTEUR_FIXE) {
        mode = "fixe";
    } else {
        mode = "aleatoire";
    }
    fprintf(f, "seuil_min = %.2f\n", config->seuil_min);
    fprintf(f, "seuil_max = %.2f\n", config->seuil_max);
    fprintf(f, "intervalle_mesure = %d\n", config->intervalle_mesure);
    fprintf(f, "alertes_consecutives = %d\n", config->alertes_consecutives);
    fprintf(f, "hysteresis = %.2f\n", config->hysteresis);
    fprintf(f, "ecart_niveau1 = %.2f\n", config->ecart_niveau1);
    fprintf(f, "ecart_niveau2 = %.2f\n", config->ecart_niveau2);
    fprintf(f, "critique_immediat = %d\n", config->critique_immediat);
    fprintf(f, "capteur_mode = %s\n", mode);
    fprintf(f, "temperature_fixe = %.2f\n", config->temperature_fixe);
    fprintf(f, "capteur_pas = %.2f\n", config->capteur_pas);
    fprintf(f, "capteur_perturbation = %.2f\n", config->capteur_perturbation);
    fprintf(f, "graine = %u\n", config->graine);

    if (ferror(f)) {
        err = errno;
        fclose(f);
        errno = err;
        return 0;
    }
    if (fclose(f) != 0) {
        return 0;
    }
    return 1;
}

void config_afficher(Config *config, FILE *sortie)
{
    char *mode;

    if (config->capteur_mode == CAPTEUR_FIXE) {
        mode = "fixe";
    } else {
        mode = "aleatoire";
    }
    fprintf(sortie, "Configuration courante :\n");
    fprintf(sortie, "  seuil_min            = %.2f °C\n", config->seuil_min);
    fprintf(sortie, "  seuil_max            = %.2f °C\n", config->seuil_max);
    fprintf(sortie, "  intervalle_mesure    = %d s\n", config->intervalle_mesure);
    fprintf(sortie, "  alertes_consecutives = %d\n", config->alertes_consecutives);
    fprintf(sortie, "  hysteresis           = %.2f °C\n", config->hysteresis);
    fprintf(sortie, "  ecart_niveau1        = %.2f °C\n", config->ecart_niveau1);
    fprintf(sortie, "  ecart_niveau2        = %.2f °C\n", config->ecart_niveau2);
    fprintf(sortie, "  critique_immediat    = %d\n", config->critique_immediat);
    fprintf(sortie, "  capteur_mode         = %s\n", mode);
    fprintf(sortie, "  temperature_fixe     = %.2f °C\n", config->temperature_fixe);
    fprintf(sortie, "  capteur_pas          = %.2f °C\n", config->capteur_pas);
    fprintf(sortie, "  capteur_perturbation = %.2f %%\n", config->capteur_perturbation);
    fprintf(sortie, "  graine               = %u\n", config->graine);
}
