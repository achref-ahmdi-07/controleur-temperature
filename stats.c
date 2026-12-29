#include "controleur.h"

#include <errno.h>
#include <string.h>

void stats_init(Statistiques *st)
{
    memset(st, 0, sizeof(Statistiques));
}

void stats_ajouter(Statistiques *st, Mesure *mesure, int intervalle_mesure)
{
    if (st->nb_mesures == 0) {
        st->minimum = mesure->temperature;
        st->maximum = mesure->temperature;
        st->premiere = mesure->horodatage;
    } else {
        if (mesure->temperature < st->minimum) {
            st->minimum = mesure->temperature;
        }
        if (mesure->temperature > st->maximum) {
            st->maximum = mesure->temperature;
        }
    }
    st->derniere = mesure->horodatage;
    st->nb_mesures++;
    st->somme = st->somme + mesure->temperature;

    if (mesure->niveau >= NIVEAU_1 && mesure->niveau <= NIVEAU_3) {
        st->nb_alertes[mesure->niveau]++;
        st->nb_mesures_alerte++;
        st->duree_alerte = st->duree_alerte + intervalle_mesure;
        if (st->precedent_en_alerte == 0) {
            st->nb_episodes++;
        }
        st->precedent_en_alerte = 1;
    } else {
        st->precedent_en_alerte = 0;
    }
}

int stats_depuis_journal(char *chemin, int intervalle_mesure, Statistiques *st, char *erreur,
                         size_t taille)
{
    FILE *f;
    char ligne[TAILLE_LIGNE];
    char date[11];
    char derniere_date[11] = "";
    Mesure m;
    long valides = 0;

    stats_init(st);
    f = fopen(chemin, "r");
    if (f == NULL) {
        snprintf(erreur, taille, "impossible d'ouvrir le journal '%s' : %s", chemin, strerror(errno));
        return 0;
    }
    while (journal_lire_ligne(f, ligne, sizeof ligne)) {
        if (journal_analyser_ligne(ligne, &m)) {
            formater_date(m.horodatage, derniere_date, sizeof derniere_date);
            valides++;
        }
    }
    if (ferror(f)) {
        snprintf(erreur, taille, "erreur de lecture de '%s'", chemin);
        fclose(f);
        return 0;
    }
    if (valides == 0) {
        snprintf(erreur, taille, "le journal '%s' ne contient aucune mesure valide", chemin);
        fclose(f);
        return 0;
    }
    rewind(f);
    memcpy(st->date, derniere_date, sizeof st->date);
    while (journal_lire_ligne(f, ligne, sizeof ligne)) {
        if (journal_analyser_ligne(ligne, &m)) {
            formater_date(m.horodatage, date, sizeof date);
            if (strcmp(date, derniere_date) == 0) {
                stats_ajouter(st, &m, intervalle_mesure);
            }
        } else if (ligne[0] != '\0') {
            st->lignes_ignorees++;
        }
    }
    fclose(f);
    return 1;
}

void stats_formater_duree(long secondes, char *tampon, size_t taille)
{
    snprintf(tampon, taille, "%ld h %02ld min %02ld s (%ld s)", secondes / 3600,
             (secondes % 3600) / 60, secondes % 60, secondes);
}

void stats_imprimer_rapport(FILE *sortie, Config *config, Statistiques *st)
{
    char debut[32];
    char fin[32];
    char genere[32];
    char duree[64];

    formater_horodatage(st->premiere, debut, sizeof debut);
    formater_horodatage(st->derniere, fin, sizeof fin);
    formater_horodatage(time(NULL), genere, sizeof genere);
    stats_formater_duree(st->duree_alerte, duree, sizeof duree);

    fprintf(sortie, "==============================================================\n");
    fprintf(sortie, " RAPPORT JOURNALIER - Contrôleur Intelligent de Température\n");
    fprintf(sortie, "==============================================================\n");
    fprintf(sortie, "Date du rapport        : %s\n", st->date);
    fprintf(sortie, "Généré le              : %s\n", genere);
    fprintf(sortie, "Première mesure        : %s\n", debut);
    fprintf(sortie, "Dernière mesure        : %s\n", fin);
    fprintf(sortie, "Seuils                 : seuil_min = %.2f °C ; seuil_max = %.2f °C\n",
            config->seuil_min, config->seuil_max);
    fprintf(sortie, "Intervalle de mesure   : %d s\n", config->intervalle_mesure);
    fprintf(sortie, "Nombre de mesures      : %ld\n\n", st->nb_mesures);

    fprintf(sortie, "--- Températures ---\n");
    fprintf(sortie, "Température moyenne    : %.2f °C\n", st->somme / (double)st->nb_mesures);
    fprintf(sortie, "Température minimale   : %.2f °C\n", st->minimum);
    fprintf(sortie, "Température maximale   : %.2f °C\n\n", st->maximum);

    fprintf(sortie, "--- Alertes (nombre de mesures en alerte, par niveau) ---\n");
    fprintf(sortie, "Niveau 1 (avertissement) : %ld\n", st->nb_alertes[NIVEAU_1]);
    fprintf(sortie, "Niveau 2 (modérée)       : %ld\n", st->nb_alertes[NIVEAU_2]);
    fprintf(sortie, "Niveau 3 (critique)      : %ld\n", st->nb_alertes[NIVEAU_3]);
    fprintf(sortie, "Total des mesures en alerte : %ld\n", st->nb_mesures_alerte);
    fprintf(sortie, "Épisodes d'alerte distincts : %ld\n\n", st->nb_episodes);

    fprintf(sortie, "--- Durée ---\n");
    fprintf(sortie, "Durée totale en état d'alerte : %s\n", duree);
    if (st->lignes_ignorees > 0) {
        fprintf(sortie, "\nNote : %ld ligne(s) invalide(s) ignorée(s) dans le journal.\n",
                st->lignes_ignorees);
    }
}

int stats_generer_rapport(Config *config, char *chemin_journal, char *chemin_rapport,
                          Statistiques *st, char *erreur, size_t taille)
{
    FILE *f;

    if (!stats_depuis_journal(chemin_journal, config->intervalle_mesure, st, erreur, taille)) {
        return 0;
    }
    f = fopen(chemin_rapport, "w");
    if (f == NULL) {
        snprintf(erreur, taille, "impossible de créer '%s' : %s", chemin_rapport, strerror(errno));
        return 0;
    }
    stats_imprimer_rapport(f, config, st);
    if (ferror(f) || fclose(f) != 0) {
        snprintf(erreur, taille, "erreur d'écriture de '%s'", chemin_rapport);
        return 0;
    }
    return 1;
}
