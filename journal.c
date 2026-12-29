#include "controleur.h"

#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void formater_horodatage(time_t instant, char *tampon, size_t taille)
{
    struct tm t;

    if (localtime_r(&instant, &t) == NULL || strftime(tampon, taille, "%Y-%m-%d %H:%M:%S", &t) == 0) {
        snprintf(tampon, taille, "date-invalide");
    }
}

void formater_date(time_t instant, char *tampon, size_t taille)
{
    struct tm t;

    if (localtime_r(&instant, &t) == NULL || strftime(tampon, taille, "%Y-%m-%d", &t) == 0) {
        snprintf(tampon, taille, "date-invalide");
    }
}

Journal *journal_ouvrir(char *chemin, int ecraser, char *erreur, size_t taille)
{
    Journal *j;
    char *mode;

    j = malloc(sizeof(Journal));
    if (j == NULL) {
        snprintf(erreur, taille, "mémoire insuffisante");
        return NULL;
    }
    if (ecraser) {
        mode = "w";
    } else {
        mode = "a";
    }
    j->f = fopen(chemin, mode);
    if (j->f == NULL) {
        snprintf(erreur, taille, "impossible d'ouvrir le journal '%s' : %s", chemin, strerror(errno));
        free(j);
        return NULL;
    }
    return j;
}

void journal_formater(Config *config, Mesure *mesure, char *tampon, size_t taille)
{
    char date[32];

    formater_horodatage(mesure->horodatage, date, sizeof date);
    snprintf(tampon, taille, "%s | %.2f | %s | niveau=%d | hors_plage=%d/%d", date,
             mesure->temperature, alertes_nom_etat(mesure->etat), (int)mesure->niveau,
             mesure->consecutives, config->alertes_consecutives);
}

int journal_ecrire(Journal *journal, Config *config, Mesure *mesure)
{
    char ligne[TAILLE_LIGNE];

    journal_formater(config, mesure, ligne, sizeof ligne);
    if (fprintf(journal->f, "%s\n", ligne) < 0) {
        return 0;
    }
    if (fflush(journal->f) != 0) {
        return 0;
    }
    return 1;
}

int journal_fermer(Journal *journal)
{
    int ok;

    if (journal == NULL) {
        return 1;
    }
    ok = 0;
    if (fclose(journal->f) == 0) {
        ok = 1;
    }
    free(journal);
    return ok;
}

int journal_analyser_ligne(char *ligne, Mesure *mesure)
{
    int an, mois, jour, h, mi, s, niveau;
    double temperature;
    char etat[32];
    struct tm t;
    time_t instant;

    if (sscanf(ligne, "%4d-%2d-%2d %2d:%2d:%2d | %lf | %31s | niveau=%d", &an, &mois, &jour, &h,
               &mi, &s, &temperature, etat, &niveau) != 9) {
        return 0;
    }
    if (mois < 1 || mois > 12 || jour < 1 || jour > 31) {
        return 0;
    }
    if (h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s > 60) {
        return 0;
    }
    if (niveau < 0 || niveau > 3 || !isfinite(temperature)) {
        return 0;
    }
    memset(&t, 0, sizeof t);
    t.tm_year = an - 1900;
    t.tm_mon = mois - 1;
    t.tm_mday = jour;
    t.tm_hour = h;
    t.tm_min = mi;
    t.tm_sec = s;
    t.tm_isdst = -1;
    instant = mktime(&t);
    if (instant == (time_t)-1) {
        return 0;
    }
    memset(mesure, 0, sizeof(Mesure));
    if (strcmp(etat, "NORMAL") == 0) {
        mesure->etat = ETAT_NORMAL;
    } else if (strcmp(etat, "SURVEILLANCE") == 0) {
        mesure->etat = ETAT_SURVEILLANCE;
    } else if (strcmp(etat, "ALERTE") == 0) {
        mesure->etat = ETAT_ALERTE;
    } else if (strcmp(etat, "ALERTE_MAINTENUE") == 0) {
        mesure->etat = ETAT_ALERTE_MAINTENUE;
    } else {
        return 0;
    }
    mesure->horodatage = instant;
    mesure->temperature = temperature;
    mesure->niveau = (NiveauAlerte)niveau;
    return 1;
}

int journal_lire_ligne(FILE *f, char *tampon, size_t taille)
{
    size_t n;
    int c;

    if (fgets(tampon, (int)taille, f) == NULL) {
        return 0;
    }
    n = strlen(tampon);
    if (n > 0 && tampon[n - 1] == '\n') {
        n--;
        tampon[n] = '\0';
    } else if (!feof(f)) {
        c = fgetc(f);
        while (c != '\n' && c != EOF) {
            c = fgetc(f);
        }
    }
    if (n > 0 && tampon[n - 1] == '\r') {
        tampon[n - 1] = '\0';
    }
    return 1;
}
