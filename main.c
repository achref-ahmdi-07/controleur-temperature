#include "controleur.h"

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SEUIL_AFFICHAGE_COMPLET 100L
#define MAX_TEMPS_REEL 1000L

typedef struct {
    char *chemin_config;
    int a_simuler;
    long simuler;
    int a_temperature;
    double temperature;
    int rapport;
} Options;

typedef struct {
    Config config;
    char *chemin_config;
    EtatControleur etat;
    Capteur *capteur;
} Session;

static void attendre_secondes(int secondes)
{
    struct timespec ts;
    int r;

    ts.tv_sec = secondes;
    ts.tv_nsec = 0;
    r = nanosleep(&ts, &ts);
    while (r == -1 && errno == EINTR) {
        r = nanosleep(&ts, &ts);
    }
}

static void afficher_aide(void)
{
    printf("Contrôleur Intelligent de Température - ENSI 2025-2026\n\n");
    printf("Usage : ./controleur [options]\n\n");
    printf("Options :\n");
    printf("  --config FICHIER    fichier de configuration (défaut : %s)\n", FICHIER_CONFIG_DEFAUT);
    printf("  --simuler N         N mesures enchaînées sans attente (horloge virtuelle),\n");
    printf("                      journal réinitialisé puis rapport généré\n");
    printf("  --temperature X     utilise une température fixe X (°C) au lieu du capteur ;\n");
    printf("                      seule : 1 mesure en temps réel ; avec --simuler : N mesures\n");
    printf("  --rapport           génère %s à partir de %s\n", FICHIER_RAPPORT, FICHIER_JOURNAL);
    printf("  --help              affiche cette aide\n\n");
    printf("Sans option de traitement, le menu interactif est lancé.\n");
}

static int lire_reel_arg(char *texte, double *valeur)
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

static int lire_entier_arg(char *texte, long *valeur)
{
    char *fin = NULL;
    long v;

    errno = 0;
    v = strtol(texte, &fin, 10);
    if (fin == texte || *fin != '\0' || errno == ERANGE) {
        return 0;
    }
    *valeur = v;
    return 1;
}

static int analyser_arguments(int argc, char **argv, Options *opt)
{
    int i;
    char *a;
    char *v;
    long n;
    double t;

    for (i = 1; i < argc; i++) {
        a = argv[i];
        if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
            afficher_aide();
            return 0;
        } else if (strcmp(a, "--rapport") == 0) {
            opt->rapport = 1;
        } else if (strcmp(a, "--config") == 0 || strcmp(a, "--simuler") == 0 ||
                   strcmp(a, "--temperature") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erreur : l'option %s attend une valeur. Essayez --help.\n", a);
                return 2;
            }
            i++;
            v = argv[i];
            if (strcmp(a, "--config") == 0) {
                opt->chemin_config = v;
            } else if (strcmp(a, "--simuler") == 0) {
                if (!lire_entier_arg(v, &n)) {
                    fprintf(stderr, "Erreur : --simuler attend un entier (reçu '%s').\n", v);
                    return 2;
                }
                if (n < 1 || n > MAX_SIMULATION) {
                    fprintf(stderr, "Erreur : N doit être compris entre 1 et %ld (reçu %ld).\n",
                            MAX_SIMULATION, n);
                    return 2;
                }
                opt->a_simuler = 1;
                opt->simuler = n;
            } else {
                if (!lire_reel_arg(v, &t) || t < TEMPERATURE_ABSOLUE_MIN || t > TEMPERATURE_ABSOLUE_MAX) {
                    fprintf(stderr,
                            "Erreur : --temperature attend un nombre dans [%.0f ; %.0f] °C (reçu '%s').\n",
                            TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX, v);
                    return 2;
                }
                opt->a_temperature = 1;
                opt->temperature = t;
            }
        } else {
            fprintf(stderr, "Erreur : option inconnue '%s'. Essayez --help.\n", a);
            return 2;
        }
    }
    return -1;
}

static int cycle_mesure(Config *config, EtatControleur *etat, Capteur *capteur, Journal *journal,
                        int afficher_normal)
{
    Mesure m;
    char date[32];
    char message[TAILLE_MESSAGE];

    memset(&m, 0, sizeof m);
    m.horodatage = horloge_lire(&etat->horloge);
    m.temperature = capteur_lire(capteur);
    alertes_evaluer(config, etat, &m);

    if (afficher_normal || m.etat != ETAT_NORMAL || m.fin_alerte) {
        formater_horodatage(m.horodatage, date, sizeof date);
        alertes_message(config, &m, message, sizeof message);
        printf("[%s] %6.2f °C | %s\n", date, m.temperature, message);
    }
    if (!journal_ecrire(journal, config, &m)) {
        fprintf(stderr, "Erreur : écriture dans %s impossible : %s\n", FICHIER_JOURNAL, strerror(errno));
        return 0;
    }
    return 1;
}

static int generer_et_afficher_rapport(Config *config)
{
    Statistiques st;
    char erreur[TAILLE_MESSAGE];

    if (!stats_generer_rapport(config, FICHIER_JOURNAL, FICHIER_RAPPORT, &st, erreur, sizeof erreur)) {
        fprintf(stderr, "Erreur : %s\n", erreur);
        return 1;
    }
    printf("\nRapport généré : %s\n\n", FICHIER_RAPPORT);
    stats_imprimer_rapport(stdout, config, &st);
    return 0;
}

static int executer_simulation(Config *config, long n, int a_temperature, double temperature)
{
    Capteur *capteur;
    Journal *journal;
    EtatControleur etat;
    char erreur[TAILLE_MESSAGE];
    char debut[32];
    long i;
    int ok;
    int afficher_tout;

    capteur = capteur_creer(config);
    if (capteur == NULL) {
        fprintf(stderr, "Erreur : mémoire insuffisante.\n");
        return 1;
    }
    if (a_temperature) {
        capteur_definir_fixe(capteur, temperature);
    }
    journal = journal_ouvrir(FICHIER_JOURNAL, 1, erreur, sizeof erreur);
    if (journal == NULL) {
        fprintf(stderr, "Erreur : %s\n", erreur);
        capteur_detruire(capteur);
        return 1;
    }
    etat_init(&etat);
    horloge_init_virtuelle(&etat.horloge, minuit_aujourdhui());
    formater_horodatage(etat.horloge.instant, debut, sizeof debut);
    printf("Simulation accélérée : %ld mesure(s), pas virtuel de %d s, début %s.\n", n,
           config->intervalle_mesure, debut);
    printf("%s est réinitialisé pour cette simulation.\n", FICHIER_JOURNAL);
    if (n > SEUIL_AFFICHAGE_COMPLET) {
        printf("(Plus de %ld mesures : seules les mesures anormales sont affichées.)\n",
               SEUIL_AFFICHAGE_COMPLET);
    }
    if (n <= SEUIL_AFFICHAGE_COMPLET) {
        afficher_tout = 1;
    } else {
        afficher_tout = 0;
    }
    ok = 1;
    i = 0;
    while (i < n && ok) {
        ok = cycle_mesure(config, &etat, capteur, journal, afficher_tout);
        horloge_avancer(&etat.horloge, config->intervalle_mesure);
        i++;
    }
    if (!journal_fermer(journal)) {
        fprintf(stderr, "Erreur : fermeture de %s impossible.\n", FICHIER_JOURNAL);
        ok = 0;
    }
    capteur_detruire(capteur);
    if (!ok) {
        return 1;
    }
    return generer_et_afficher_rapport(config);
}

static int executer_mesure_unique(Config *config, double temperature)
{
    Capteur *capteur;
    Journal *journal;
    EtatControleur etat;
    char erreur[TAILLE_MESSAGE];
    int ok;

    capteur = capteur_creer(config);
    if (capteur == NULL) {
        fprintf(stderr, "Erreur : mémoire insuffisante.\n");
        return 1;
    }
    capteur_definir_fixe(capteur, temperature);
    journal = journal_ouvrir(FICHIER_JOURNAL, 0, erreur, sizeof erreur);
    if (journal == NULL) {
        fprintf(stderr, "Erreur : %s\n", erreur);
        capteur_detruire(capteur);
        return 1;
    }
    etat_init(&etat);
    ok = cycle_mesure(config, &etat, capteur, journal, 1);
    if (!journal_fermer(journal)) {
        ok = 0;
    }
    capteur_detruire(capteur);
    if (!ok) {
        return 1;
    }
    return generer_et_afficher_rapport(config);
}

static int saisir(char *invite, char *tampon, size_t taille)
{
    size_t n;

    printf("%s", invite);
    fflush(stdout);
    if (fgets(tampon, (int)taille, stdin) == NULL) {
        return 0;
    }
    n = strlen(tampon);
    while (n > 0 && (tampon[n - 1] == '\n' || tampon[n - 1] == '\r')) {
        n--;
        tampon[n] = '\0';
    }
    return 1;
}

static int saisir_entier(char *invite, long bas, long haut, long *valeur)
{
    char tampon[64];
    long v;

    if (!saisir(invite, tampon, sizeof tampon)) {
        return -1;
    }
    if (!lire_entier_arg(tampon, &v) || v < bas || v > haut) {
        printf("Valeur invalide : entier entre %ld et %ld attendu.\n", bas, haut);
        return 0;
    }
    *valeur = v;
    return 1;
}

static int recreer_capteur(Session *s)
{
    capteur_detruire(s->capteur);
    s->capteur = capteur_creer(&s->config);
    etat_init(&s->etat);
    if (s->capteur == NULL) {
        return 0;
    }
    return 1;
}

static void menu_modifier_config(Session *s)
{
    Config nouvelle;
    char tampon[64];
    char erreur[TAILLE_MESSAGE];
    double v;
    long n;

    nouvelle = s->config;
    printf("Modification de la configuration (Entrée = valeur inchangée).\n");

    printf("seuil_min [%.2f] : ", s->config.seuil_min);
    if (!saisir("", tampon, sizeof tampon)) {
        return;
    }
    if (tampon[0] != '\0') {
        if (!lire_reel_arg(tampon, &v)) {
            printf("Valeur invalide ('%s') : nombre décimal attendu. Aucune modification.\n", tampon);
            return;
        }
        nouvelle.seuil_min = v;
    }
    printf("seuil_max [%.2f] : ", s->config.seuil_max);
    if (!saisir("", tampon, sizeof tampon)) {
        return;
    }
    if (tampon[0] != '\0') {
        if (!lire_reel_arg(tampon, &v)) {
            printf("Valeur invalide ('%s') : nombre décimal attendu. Aucune modification.\n", tampon);
            return;
        }
        nouvelle.seuil_max = v;
    }
    printf("intervalle_mesure en secondes [%d] : ", s->config.intervalle_mesure);
    if (!saisir("", tampon, sizeof tampon)) {
        return;
    }
    if (tampon[0] != '\0') {
        if (!lire_entier_arg(tampon, &n) || n < INT_MIN || n > INT_MAX) {
            printf("Valeur invalide ('%s') : entier attendu. Aucune modification.\n", tampon);
            return;
        }
        nouvelle.intervalle_mesure = (int)n;
    }
    if (!config_valider(&nouvelle, erreur, sizeof erreur)) {
        printf("Configuration refusée : %s\nAucune modification.\n", erreur);
        return;
    }
    if (!config_ecrire(s->chemin_config, &nouvelle)) {
        printf("Erreur : impossible d'écrire '%s' : %s\nAucune modification.\n", s->chemin_config,
               strerror(errno));
        return;
    }
    s->config = nouvelle;
    if (!recreer_capteur(s)) {
        printf("Erreur : mémoire insuffisante.\n");
        return;
    }
    printf("Configuration enregistrée dans %s.\n", s->chemin_config);
}

static void menu_mesures(Session *s, int nombre, int temps_reel, int a_temperature,
                         double temperature)
{
    Journal *journal;
    char erreur[TAILLE_MESSAGE];
    int i;
    int ok;

    journal = journal_ouvrir(FICHIER_JOURNAL, 0, erreur, sizeof erreur);
    if (journal == NULL) {
        printf("Erreur : %s\n", erreur);
        return;
    }
    for (i = 0; i < nombre; i++) {
        if (a_temperature) {
            capteur_definir_fixe(s->capteur, temperature);
        }
        ok = cycle_mesure(&s->config, &s->etat, s->capteur, journal, 1);
        if (!ok) {
            break;
        }
        if (temps_reel && i + 1 < nombre) {
            attendre_secondes(s->config.intervalle_mesure);
        }
    }
    if (!journal_fermer(journal)) {
        printf("Erreur : fermeture de %s impossible.\n", FICHIER_JOURNAL);
    }
    if (a_temperature) {
        recreer_capteur(s);
    }
}

static int menu_principal(Config *config, char *chemin_config)
{
    Session s;
    char tampon[64];
    int fin;
    long choix;
    long n;
    int r;
    double t;

    s.config = *config;
    s.chemin_config = chemin_config;
    s.capteur = NULL;
    etat_init(&s.etat);
    s.capteur = capteur_creer(&s.config);
    if (s.capteur == NULL) {
        fprintf(stderr, "Erreur : mémoire insuffisante.\n");
        return 1;
    }
    printf("=== Contrôleur Intelligent de Température (ENSI 2025-2026) ===\n");

    fin = 0;
    while (!fin) {
        choix = 0;
        n = 0;
        printf("\n--- Menu ---\n");
        printf(" 1. Afficher la configuration\n");
        printf(" 2. Modifier la configuration (seuil_min, seuil_max, intervalle_mesure)\n");
        printf(" 3. Effectuer une mesure (capteur simulé)\n");
        printf(" 4. Injecter une température manuelle (test)\n");
        printf(" 5. Surveillance en temps réel (N mesures)\n");
        printf(" 6. Simulation accélérée (N mesures, horloge virtuelle)\n");
        printf(" 7. Générer et afficher le rapport journalier\n");
        printf(" 0. Quitter\n");
        if (!saisir("Votre choix : ", tampon, sizeof tampon)) {
            printf("\nFin de l'entrée : fermeture du programme.\n");
            break;
        }
        if (!lire_entier_arg(tampon, &choix)) {
            printf("Choix invalide : '%s'.\n", tampon);
            continue;
        }
        if (choix == 1) {
            config_afficher(&s.config, stdout);
        } else if (choix == 2) {
            menu_modifier_config(&s);
        } else if (choix == 3) {
            menu_mesures(&s, 1, 0, 0, 0.0);
        } else if (choix == 4) {
            if (!saisir("Température à injecter (°C) : ", tampon, sizeof tampon)) {
                fin = 1;
            } else if (!lire_reel_arg(tampon, &t) || t < TEMPERATURE_ABSOLUE_MIN ||
                       t > TEMPERATURE_ABSOLUE_MAX) {
                printf("Valeur invalide : nombre dans [%.0f ; %.0f] attendu.\n",
                       TEMPERATURE_ABSOLUE_MIN, TEMPERATURE_ABSOLUE_MAX);
            } else {
                menu_mesures(&s, 1, 0, 1, t);
            }
        } else if (choix == 5) {
            r = saisir_entier("Nombre de mesures (1 à 1000) : ", 1, MAX_TEMPS_REEL, &n);
            if (r < 0) {
                fin = 1;
            } else if (r > 0) {
                printf("Une mesure toutes les %d s (Ctrl+C pour interrompre).\n",
                       s.config.intervalle_mesure);
                menu_mesures(&s, (int)n, 1, 0, 0.0);
            }
        } else if (choix == 6) {
            r = saisir_entier("Nombre de mesures simulées : ", 1, MAX_SIMULATION, &n);
            if (r < 0) {
                fin = 1;
            } else if (r > 0) {
                if (!saisir("Cela réinitialise journal.txt. Continuer ? (o/n) : ", tampon,
                            sizeof tampon)) {
                    fin = 1;
                } else if (tampon[0] == 'o' || tampon[0] == 'O') {
                    executer_simulation(&s.config, n, 0, 0.0);
                } else {
                    printf("Simulation annulée.\n");
                }
            }
        } else if (choix == 7) {
            generer_et_afficher_rapport(&s.config);
        } else if (choix == 0) {
            printf("Au revoir.\n");
            fin = 1;
        } else {
            printf("Choix invalide : %ld.\n", choix);
        }
    }
    capteur_detruire(s.capteur);
    return 0;
}

int main(int argc, char **argv)
{
    Options opt;
    Config config;
    char erreur[TAILLE_MESSAGE];
    StatutConfig statut;
    int code;

    memset(&opt, 0, sizeof opt);
    opt.chemin_config = FICHIER_CONFIG_DEFAUT;
    code = analyser_arguments(argc, argv, &opt);
    if (code >= 0) {
        return code;
    }

    statut = config_charger(opt.chemin_config, &config, erreur, sizeof erreur);
    if (statut == CONFIG_ERREUR) {
        fprintf(stderr, "Erreur de configuration : %s\n", erreur);
        return 2;
    }
    if (statut == CONFIG_CREEE) {
        printf("Fichier de configuration '%s' introuvable : créé avec les valeurs par défaut.\n",
               opt.chemin_config);
    }

    if (opt.a_simuler) {
        return executer_simulation(&config, opt.simuler, opt.a_temperature, opt.temperature);
    }
    if (opt.a_temperature) {
        return executer_mesure_unique(&config, opt.temperature);
    }
    if (opt.rapport) {
        return generer_et_afficher_rapport(&config);
    }
    return menu_principal(&config, opt.chemin_config);
}
