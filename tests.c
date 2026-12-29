#include "controleur.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CFG "tmp_test_config.txt"
#define JNL "tmp_test_journal.txt"
#define RAP "tmp_test_rapport.txt"

static int nb_verifs = 0;
static int nb_echecs = 0;

static void verifier(int condition, int ligne)
{
    nb_verifs++;
    if (!condition) {
        nb_echecs++;
        printf("    ECHEC (ligne %d)\n", ligne);
    }
}

static void afficher_groupe(char *nom, int echecs_avant)
{
    if (nb_echecs == echecs_avant) {
        printf("[OK] %s\n", nom);
    } else {
        printf("[ECHEC] %s\n", nom);
    }
}

static int proche(double a, double b)
{
    return fabs(a - b) < 1e-6;
}

static void ecrire_texte(char *chemin, char *texte)
{
    FILE *f = fopen(chemin, "w");

    if (f != NULL) {
        fputs(texte, f);
        fclose(f);
    }
}

static int fichier_contient(char *chemin, char *motif)
{
    char tampon[8192];
    size_t n;
    FILE *f = fopen(chemin, "r");

    if (f == NULL) {
        return 0;
    }
    n = fread(tampon, 1, sizeof tampon - 1, f);
    tampon[n] = '\0';
    fclose(f);
    return strstr(tampon, motif) != NULL;
}

static Mesure evaluer(Config *cfg, EtatControleur *etat, double temperature)
{
    Mesure m;

    memset(&m, 0, sizeof m);
    m.temperature = temperature;
    alertes_evaluer(cfg, etat, &m);
    return m;
}

static void test_config_validation(void)
{
    Config c;
    char err[TAILLE_MESSAGE] = "";

    config_defaut(&c);
    verifier(config_valider(&c, err, sizeof err), __LINE__);

    c.seuil_min = 30.0;
    c.seuil_max = 20.0;
    verifier(!config_valider(&c, err, sizeof err), __LINE__);
    verifier(strstr(err, "incohérents") != NULL, __LINE__);

    config_defaut(&c);
    c.seuil_max = c.seuil_min;
    verifier(!config_valider(&c, err, sizeof err), __LINE__);

    config_defaut(&c);
    c.intervalle_mesure = 0;
    verifier(!config_valider(&c, err, sizeof err), __LINE__);
    verifier(strstr(err, "intervalle_mesure") != NULL, __LINE__);

    config_defaut(&c);
    c.alertes_consecutives = 0;
    verifier(!config_valider(&c, err, sizeof err), __LINE__);

    config_defaut(&c);
    c.hysteresis = 5.0;
    verifier(!config_valider(&c, err, sizeof err), __LINE__);

    config_defaut(&c);
    c.ecart_niveau2 = c.ecart_niveau1;
    verifier(!config_valider(&c, err, sizeof err), __LINE__);

    config_defaut(&c);
    c.seuil_max = 200.0;
    verifier(!config_valider(&c, err, sizeof err), __LINE__);
}

static void test_config_fichier(void)
{
    Config c, d;
    char err[TAILLE_MESSAGE] = "";

    remove(CFG);
    verifier(config_charger(CFG, &c, err, sizeof err) == CONFIG_CREEE, __LINE__);
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_OK, __LINE__);
    verifier(proche(d.seuil_min, 18.0) && proche(d.seuil_max, 26.0), __LINE__);
    verifier(d.intervalle_mesure == 300 && d.alertes_consecutives == 3, __LINE__);

    config_defaut(&c);
    c.seuil_min = 10.5;
    c.seuil_max = 30.0;
    c.intervalle_mesure = 60;
    c.alertes_consecutives = 5;
    c.hysteresis = 0.5;
    c.capteur_mode = CAPTEUR_FIXE;
    c.temperature_fixe = 21.25;
    c.graine = 123;
    verifier(config_ecrire(CFG, &c), __LINE__);
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_OK, __LINE__);
    verifier(proche(d.seuil_min, 10.5) && proche(d.seuil_max, 30.0), __LINE__);
    verifier(d.intervalle_mesure == 60 && d.alertes_consecutives == 5, __LINE__);
    verifier(proche(d.hysteresis, 0.5) && d.capteur_mode == CAPTEUR_FIXE, __LINE__);
    verifier(proche(d.temperature_fixe, 21.25) && d.graine == 123, __LINE__);

    ecrire_texte(CFG, "# commentaire\n\nseuil_min = 15 # bas\nseuil_max=30\nintervalle_mesure=60\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_OK, __LINE__);
    verifier(proche(d.seuil_min, 15.0) && proche(d.seuil_max, 30.0), __LINE__);
    verifier(d.intervalle_mesure == 60, __LINE__);

    ecrire_texte(CFG, "seuil_min = abc\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_ERREUR, __LINE__);
    verifier(strstr(err, "ligne 1") != NULL && strstr(err, "seuil_min") != NULL, __LINE__);

    ecrire_texte(CFG, "intervalle_mesure = 1.5\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_ERREUR, __LINE__);

    ecrire_texte(CFG, "seuil_min = nan\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_ERREUR, __LINE__);

    ecrire_texte(CFG, "capteur_mode = chaud\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_ERREUR, __LINE__);

    ecrire_texte(CFG, "foo = 1\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_ERREUR, __LINE__);
    verifier(strstr(err, "inconnue") != NULL, __LINE__);

    ecrire_texte(CFG, "seuil_min 18\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_ERREUR, __LINE__);
    verifier(strstr(err, "format") != NULL, __LINE__);

    ecrire_texte(CFG, "seuil_min = 30\nseuil_max = 20\n");
    verifier(config_charger(CFG, &d, err, sizeof err) == CONFIG_ERREUR, __LINE__);
    verifier(strstr(err, "incohérents") != NULL, __LINE__);

    remove(CFG);
}

static void test_capteur(void)
{
    Config cfg;
    Capteur *a, *b, *c;
    int i, identiques = 1, bornes = 1, differences = 0;

    config_defaut(&cfg);
    cfg.capteur_mode = CAPTEUR_FIXE;
    cfg.temperature_fixe = 22.34;
    a = capteur_creer(&cfg);
    verifier(a != NULL, __LINE__);
    if (a == NULL) {
        return;
    }
    verifier(proche(capteur_lire(a), 22.34), __LINE__);
    verifier(proche(capteur_lire(a), 22.34), __LINE__);
    capteur_definir_fixe(a, 35.678);
    verifier(proche(capteur_lire(a), 35.68), __LINE__);
    capteur_detruire(a);

    cfg.capteur_mode = CAPTEUR_ALEATOIRE;
    cfg.graine = 7;
    a = capteur_creer(&cfg);
    b = capteur_creer(&cfg);
    cfg.graine = 8;
    c = capteur_creer(&cfg);
    verifier(a != NULL && b != NULL && c != NULL, __LINE__);
    if (a != NULL && b != NULL && c != NULL) {
        for (i = 0; i < 200; i++) {
            double va = capteur_lire(a), vb = capteur_lire(b), vc = capteur_lire(c);

            if (!proche(va, vb)) {
                identiques = 0;
            }
            if (!proche(va, vc)) {
                differences++;
            }
            if (va < TEMPERATURE_ABSOLUE_MIN || va > TEMPERATURE_ABSOLUE_MAX) {
                bornes = 0;
            }
        }
        verifier(identiques, __LINE__);
        verifier(differences > 0, __LINE__);
        verifier(bornes, __LINE__);
    }
    capteur_detruire(a);
    capteur_detruire(b);
    capteur_detruire(c);
}

static void test_horloge(void)
{
    Horloge h;
    time_t avant;

    horloge_init_virtuelle(&h, 1000);
    verifier(horloge_lire(&h) == 1000, __LINE__);
    horloge_avancer(&h, 300);
    verifier(horloge_lire(&h) == 1300, __LINE__);

    horloge_init_reelle(&h);
    avant = time(NULL);
    horloge_avancer(&h, 300);
    verifier(horloge_lire(&h) >= avant && horloge_lire(&h) <= avant + 2, __LINE__);
}

static void test_niveaux(void)
{
    Config c;

    config_defaut(&c);
    verifier(alertes_niveau_brut(&c, 22.0) == NIVEAU_AUCUN, __LINE__);
    verifier(alertes_niveau_brut(&c, 26.0) == NIVEAU_AUCUN, __LINE__);
    verifier(alertes_niveau_brut(&c, 18.0) == NIVEAU_AUCUN, __LINE__);
    verifier(alertes_niveau_brut(&c, 26.5) == NIVEAU_1, __LINE__);
    verifier(alertes_niveau_brut(&c, 28.0) == NIVEAU_1, __LINE__);
    verifier(alertes_niveau_brut(&c, 28.01) == NIVEAU_2, __LINE__);
    verifier(alertes_niveau_brut(&c, 31.0) == NIVEAU_2, __LINE__);
    verifier(alertes_niveau_brut(&c, 31.01) == NIVEAU_3, __LINE__);
    verifier(alertes_niveau_brut(&c, 17.5) == NIVEAU_1, __LINE__);
    verifier(alertes_niveau_brut(&c, 16.0) == NIVEAU_1, __LINE__);
    verifier(alertes_niveau_brut(&c, 15.99) == NIVEAU_2, __LINE__);
    verifier(alertes_niveau_brut(&c, 13.0) == NIVEAU_2, __LINE__);
    verifier(alertes_niveau_brut(&c, 12.99) == NIVEAU_3, __LINE__);
    verifier(proche(alertes_ecart(&c, 29.5), 3.5), __LINE__);
    verifier(proche(alertes_ecart(&c, 15.0), 3.0), __LINE__);
    verifier(proche(alertes_ecart(&c, 20.0), 0.0), __LINE__);
}

static void test_alertes_consecutives(void)
{
    Config c;
    EtatControleur e;
    Mesure m;

    config_defaut(&c);
    etat_init(&e);
    m = evaluer(&c, &e, 27.0);
    verifier(m.etat == ETAT_SURVEILLANCE && m.consecutives == 1 && m.niveau == NIVEAU_AUCUN, __LINE__);
    m = evaluer(&c, &e, 27.0);
    verifier(m.etat == ETAT_SURVEILLANCE && m.consecutives == 2 && !m.debut_alerte, __LINE__);
    m = evaluer(&c, &e, 27.0);
    verifier(m.etat == ETAT_ALERTE && m.debut_alerte && m.niveau == NIVEAU_1, __LINE__);

    etat_init(&e);
    (void)evaluer(&c, &e, 27.0);
    (void)evaluer(&c, &e, 27.0);
    m = evaluer(&c, &e, 22.0);
    verifier(m.etat == ETAT_NORMAL && m.consecutives == 0, __LINE__);
    m = evaluer(&c, &e, 27.0);
    verifier(m.etat == ETAT_SURVEILLANCE && m.consecutives == 1, __LINE__);

    c.alertes_consecutives = 1;
    etat_init(&e);
    m = evaluer(&c, &e, 27.0);
    verifier(m.etat == ETAT_ALERTE, __LINE__);

    config_defaut(&c);
    etat_init(&e);
    m = evaluer(&c, &e, 33.0);
    verifier(m.etat == ETAT_SURVEILLANCE, __LINE__);
    c.critique_immediat = 1;
    etat_init(&e);
    m = evaluer(&c, &e, 33.0);
    verifier(m.etat == ETAT_ALERTE && m.niveau == NIVEAU_3 && m.debut_alerte, __LINE__);

    config_defaut(&c);
    etat_init(&e);
    (void)evaluer(&c, &e, 27.0);
    (void)evaluer(&c, &e, 27.0);
    (void)evaluer(&c, &e, 27.0);
    m = evaluer(&c, &e, 31.5);
    verifier(m.etat == ETAT_ALERTE && m.niveau == NIVEAU_3 && !m.debut_alerte, __LINE__);
}

static void test_hysteresis(void)
{
    Config c;
    EtatControleur e;
    Mesure m;
    char msg[TAILLE_MESSAGE];

    config_defaut(&c);
    verifier(alertes_dans_zone_retour(&c, 25.0), __LINE__);
    verifier(!alertes_dans_zone_retour(&c, 25.1), __LINE__);
    verifier(alertes_dans_zone_retour(&c, 19.0), __LINE__);
    verifier(!alertes_dans_zone_retour(&c, 18.9), __LINE__);

    etat_init(&e);
    (void)evaluer(&c, &e, 27.0);
    (void)evaluer(&c, &e, 27.0);
    (void)evaluer(&c, &e, 27.0);
    m = evaluer(&c, &e, 25.5);
    verifier(m.etat == ETAT_ALERTE_MAINTENUE && m.niveau == NIVEAU_1 && !m.fin_alerte, __LINE__);
    alertes_message(&c, &m, msg, sizeof msg);
    verifier(strstr(msg, "hystérésis") != NULL, __LINE__);
    m = evaluer(&c, &e, 26.5);
    verifier(m.etat == ETAT_ALERTE, __LINE__);
    m = evaluer(&c, &e, 25.5);
    verifier(m.etat == ETAT_ALERTE_MAINTENUE, __LINE__);
    m = evaluer(&c, &e, 25.0);
    verifier(m.etat == ETAT_NORMAL && m.fin_alerte && m.niveau == NIVEAU_AUCUN, __LINE__);
    m = evaluer(&c, &e, 26.5);
    verifier(m.etat == ETAT_SURVEILLANCE && m.consecutives == 1, __LINE__);

    etat_init(&e);
    (void)evaluer(&c, &e, 17.0);
    (void)evaluer(&c, &e, 17.0);
    (void)evaluer(&c, &e, 17.0);
    m = evaluer(&c, &e, 18.5);
    verifier(m.etat == ETAT_ALERTE_MAINTENUE, __LINE__);
    m = evaluer(&c, &e, 19.0);
    verifier(m.etat == ETAT_NORMAL && m.fin_alerte, __LINE__);

    c.hysteresis = 0.0;
    etat_init(&e);
    (void)evaluer(&c, &e, 27.0);
    (void)evaluer(&c, &e, 27.0);
    (void)evaluer(&c, &e, 27.0);
    m = evaluer(&c, &e, 25.9);
    verifier(m.etat == ETAT_NORMAL && m.fin_alerte, __LINE__);
}

static void test_journal(void)
{
    Config c;
    Mesure m, r;
    char ligne[TAILLE_LIGNE];

    config_defaut(&c);
    memset(&m, 0, sizeof m);
    m.horodatage = 1700000000;
    m.temperature = 27.35;
    m.etat = ETAT_ALERTE;
    m.niveau = NIVEAU_2;
    m.consecutives = 3;
    journal_formater(&c, &m, ligne, sizeof ligne);
    verifier(strstr(ligne, "| 27.35 |") != NULL, __LINE__);
    verifier(strstr(ligne, "| ALERTE |") != NULL, __LINE__);
    verifier(strstr(ligne, "niveau=2") != NULL, __LINE__);
    verifier(journal_analyser_ligne(ligne, &r), __LINE__);
    verifier(r.horodatage == m.horodatage && proche(r.temperature, 27.35), __LINE__);
    verifier(r.etat == ETAT_ALERTE && r.niveau == NIVEAU_2, __LINE__);

    verifier(!journal_analyser_ligne("", &r), __LINE__);
    verifier(!journal_analyser_ligne("bonjour", &r), __LINE__);
    verifier(!journal_analyser_ligne("2026-03-10 08:00:00 | abc | NORMAL | niveau=0", &r), __LINE__);
    verifier(!journal_analyser_ligne("2026-03-10 08:00:00 | 20.00 | INCONNU | niveau=0", &r), __LINE__);
    verifier(!journal_analyser_ligne("2026-03-10 08:00:00 | 20.00 | NORMAL | niveau=9", &r), __LINE__);
    verifier(!journal_analyser_ligne("2026-13-10 08:00:00 | 20.00 | NORMAL | niveau=0", &r), __LINE__);
}

static void test_stats(void)
{
    Config c;
    Statistiques st, st2;
    char err[TAILLE_MESSAGE] = "";

    config_defaut(&c);
    ecrire_texte(JNL,
                 "2026-03-09 23:55:00 | 99.00 | NORMAL | niveau=0\n"
                 "2026-03-10 08:00:00 | 20.00 | NORMAL | niveau=0 | hors_plage=0/3\n"
                 "2026-03-10 08:05:00 | 30.00 | ALERTE | niveau=2 | hors_plage=3/3\n"
                 "ligne corrompue\n"
                 "2026-03-10 08:10:00 | 32.00 | ALERTE | niveau=3 | hors_plage=4/3\n"
                 "2026-03-10 08:15:00 | 24.00 | NORMAL | niveau=0 | hors_plage=0/3\n");
    verifier(stats_depuis_journal(JNL, 300, &st, err, sizeof err), __LINE__);
    verifier(strcmp(st.date, "2026-03-10") == 0, __LINE__);
    verifier(st.nb_mesures == 4, __LINE__);
    verifier(proche(st.somme / (double)st.nb_mesures, 26.5), __LINE__);
    verifier(proche(st.minimum, 20.0) && proche(st.maximum, 32.0), __LINE__);
    verifier(st.nb_alertes[NIVEAU_1] == 0 && st.nb_alertes[NIVEAU_2] == 1 &&
             st.nb_alertes[NIVEAU_3] == 1, __LINE__);
    verifier(st.nb_episodes == 1 && st.duree_alerte == 600, __LINE__);
    verifier(st.lignes_ignorees == 1, __LINE__);

    verifier(stats_generer_rapport(&c, JNL, RAP, &st2, err, sizeof err), __LINE__);
    verifier(fichier_contient(RAP, "Température moyenne    : 26.50 °C"), __LINE__);
    verifier(fichier_contient(RAP, "Température minimale   : 20.00 °C"), __LINE__);
    verifier(fichier_contient(RAP, "Température maximale   : 32.00 °C"), __LINE__);
    verifier(fichier_contient(RAP, "0 h 10 min 00 s (600 s)"), __LINE__);

    ecrire_texte(JNL, "");
    verifier(!stats_depuis_journal(JNL, 300, &st, err, sizeof err), __LINE__);
    verifier(strstr(err, "aucune mesure valide") != NULL, __LINE__);
    remove(JNL);
    verifier(!stats_depuis_journal(JNL, 300, &st, err, sizeof err), __LINE__);
    verifier(strstr(err, "impossible d'ouvrir") != NULL, __LINE__);
}

static void test_simulation_acceleree(void)
{
    Config c;
    Capteur *cap;
    Journal *j;
    EtatControleur e;
    Statistiques ref, lu;
    char err[TAILLE_MESSAGE] = "";
    time_t debut = minuit_aujourdhui();
    int i;

    config_defaut(&c);
    c.graine = 42;
    cap = capteur_creer(&c);
    j = journal_ouvrir(JNL, 1, err, sizeof err);
    verifier(cap != NULL && j != NULL, __LINE__);
    if (cap == NULL || j == NULL) {
        capteur_detruire(cap);
        journal_fermer(j);
        return;
    }
    etat_init(&e);
    horloge_init_virtuelle(&e.horloge, debut);
    stats_init(&ref);
    for (i = 0; i < 288; i++) {
        Mesure m;

        memset(&m, 0, sizeof m);
        m.horodatage = horloge_lire(&e.horloge);
        m.temperature = capteur_lire(cap);
        alertes_evaluer(&c, &e, &m);
        verifier(journal_ecrire(j, &c, &m), __LINE__);
        stats_ajouter(&ref, &m, c.intervalle_mesure);
        horloge_avancer(&e.horloge, c.intervalle_mesure);
    }
    verifier(journal_fermer(j), __LINE__);
    capteur_detruire(cap);

    verifier(ref.derniere - ref.premiere == 287L * 300L, __LINE__);
    verifier(stats_depuis_journal(JNL, c.intervalle_mesure, &lu, err, sizeof err), __LINE__);
    verifier(lu.nb_mesures == 288 && lu.nb_mesures == ref.nb_mesures, __LINE__);
    verifier(proche(lu.somme, ref.somme), __LINE__);
    verifier(proche(lu.minimum, ref.minimum) && proche(lu.maximum, ref.maximum), __LINE__);
    verifier(lu.nb_alertes[NIVEAU_1] == ref.nb_alertes[NIVEAU_1], __LINE__);
    verifier(lu.nb_alertes[NIVEAU_2] == ref.nb_alertes[NIVEAU_2], __LINE__);
    verifier(lu.nb_alertes[NIVEAU_3] == ref.nb_alertes[NIVEAU_3], __LINE__);
    verifier(lu.nb_episodes == ref.nb_episodes && lu.duree_alerte == ref.duree_alerte, __LINE__);
}

int main(void)
{
    int avant;

    setenv("TZ", "UTC", 1);
    tzset();

    printf("=== Tests unitaires du contrôleur de température ===\n");
    avant = nb_echecs;
    test_config_validation();
    afficher_groupe("test_config_validation", avant);
    avant = nb_echecs;
    test_config_fichier();
    afficher_groupe("test_config_fichier", avant);
    avant = nb_echecs;
    test_capteur();
    afficher_groupe("test_capteur", avant);
    avant = nb_echecs;
    test_horloge();
    afficher_groupe("test_horloge", avant);
    avant = nb_echecs;
    test_niveaux();
    afficher_groupe("test_niveaux", avant);
    avant = nb_echecs;
    test_alertes_consecutives();
    afficher_groupe("test_alertes_consecutives", avant);
    avant = nb_echecs;
    test_hysteresis();
    afficher_groupe("test_hysteresis", avant);
    avant = nb_echecs;
    test_journal();
    afficher_groupe("test_journal", avant);
    avant = nb_echecs;
    test_stats();
    afficher_groupe("test_stats", avant);
    avant = nb_echecs;
    test_simulation_acceleree();
    afficher_groupe("test_simulation_acceleree", avant);

    remove(CFG);
    remove(JNL);
    remove(RAP);
    printf("\nBilan : %d vérification(s), %d échec(s).\n", nb_verifs, nb_echecs);
    if (nb_echecs == 0) {
        printf("Tous les tests passent.\n");
        return 0;
    }
    return 1;
}
