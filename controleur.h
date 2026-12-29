#ifndef CONTROLEUR_H
#define CONTROLEUR_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#define FICHIER_CONFIG_DEFAUT "config.txt"
#define FICHIER_JOURNAL "journal.txt"
#define FICHIER_RAPPORT "rapport_journalier.txt"

#define TEMPERATURE_ABSOLUE_MIN (-40.0)
#define TEMPERATURE_ABSOLUE_MAX 85.0
#define TAILLE_MESSAGE 256
#define TAILLE_LIGNE 256
#define MAX_SIMULATION 1000000L

typedef enum {
    NIVEAU_AUCUN = 0,
    NIVEAU_1 = 1,
    NIVEAU_2 = 2,
    NIVEAU_3 = 3
} NiveauAlerte;

typedef enum {
    ETAT_NORMAL = 0,
    ETAT_SURVEILLANCE,
    ETAT_ALERTE,
    ETAT_ALERTE_MAINTENUE
} EtatMesure;

typedef enum {
    CAPTEUR_ALEATOIRE = 0,
    CAPTEUR_FIXE = 1
} ModeCapteur;

typedef enum {
    CONFIG_OK = 0,
    CONFIG_CREEE = 1,
    CONFIG_ERREUR = -1
} StatutConfig;

typedef struct {
    double seuil_min;
    double seuil_max;
    int intervalle_mesure;
    int alertes_consecutives;
    double hysteresis;
    double ecart_niveau1;
    double ecart_niveau2;
    int critique_immediat;
    ModeCapteur capteur_mode;
    double temperature_fixe;
    double capteur_pas;
    double capteur_perturbation;
    unsigned int graine;
} Config;

typedef struct {
    int virtuelle;
    time_t instant;
} Horloge;

typedef struct {
    time_t horodatage;
    double temperature;
    NiveauAlerte niveau_brut;
    NiveauAlerte niveau;
    EtatMesure etat;
    int consecutives;
    int debut_alerte;
    int fin_alerte;
} Mesure;

typedef struct {
    int consecutives;
    int alerte_active;
    NiveauAlerte niveau_courant;
    Horloge horloge;
} EtatControleur;

typedef struct {
    ModeCapteur mode;
    double valeur_fixe;
    double valeur;
    double centre;
    double pas;
    double perturbation;
    uint64_t etat_alea;
} Capteur;

typedef struct {
    long nb_mesures;
    double somme;
    double minimum;
    double maximum;
    long nb_alertes[4];
    long nb_mesures_alerte;
    long nb_episodes;
    long duree_alerte;
    time_t premiere;
    time_t derniere;
    int precedent_en_alerte;
    long lignes_ignorees;
    char date[11];
} Statistiques;

typedef struct {
    FILE *f;
} Journal;

void config_defaut(Config *config);
int config_valider(Config *config, char *erreur, size_t taille);
StatutConfig config_charger(char *chemin, Config *config, char *erreur, size_t taille);
int config_ecrire(char *chemin, Config *config);
void config_afficher(Config *config, FILE *sortie);

Capteur *capteur_creer(Config *config);
void capteur_definir_fixe(Capteur *capteur, double temperature);
double capteur_lire(Capteur *capteur);
void capteur_detruire(Capteur *capteur);

void horloge_init_reelle(Horloge *h);
void horloge_init_virtuelle(Horloge *h, time_t debut);
time_t horloge_lire(Horloge *h);
void horloge_avancer(Horloge *h, int secondes);
time_t minuit_aujourdhui(void);

void etat_init(EtatControleur *etat);
double alertes_ecart(Config *config, double temperature);
NiveauAlerte alertes_niveau_brut(Config *config, double temperature);
int alertes_dans_zone_retour(Config *config, double temperature);
void alertes_evaluer(Config *config, EtatControleur *etat, Mesure *mesure);
void alertes_message(Config *config, Mesure *mesure, char *tampon, size_t taille);
char *alertes_nom_niveau(NiveauAlerte niveau);
char *alertes_nom_etat(EtatMesure etat);

void formater_horodatage(time_t instant, char *tampon, size_t taille);
void formater_date(time_t instant, char *tampon, size_t taille);
Journal *journal_ouvrir(char *chemin, int ecraser, char *erreur, size_t taille);
int journal_ecrire(Journal *journal, Config *config, Mesure *mesure);
int journal_fermer(Journal *journal);
void journal_formater(Config *config, Mesure *mesure, char *tampon, size_t taille);
int journal_analyser_ligne(char *ligne, Mesure *mesure);
int journal_lire_ligne(FILE *f, char *tampon, size_t taille);

void stats_init(Statistiques *st);
void stats_ajouter(Statistiques *st, Mesure *mesure, int intervalle_mesure);
int stats_depuis_journal(char *chemin_journal, int intervalle_mesure, Statistiques *st,
                         char *erreur, size_t taille);
void stats_formater_duree(long secondes, char *tampon, size_t taille);
void stats_imprimer_rapport(FILE *sortie, Config *config, Statistiques *st);
int stats_generer_rapport(Config *config, char *chemin_journal, char *chemin_rapport,
                          Statistiques *st, char *erreur, size_t taille);

#endif
