#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>

#define NR_FIRE        10
#define NR_ACCESARI    5

enum culoare { ALB = 0, NEGRU = 1 };
static const char *nume_culoare[] = { "ALB", "NEGRU" };

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  cond  = PTHREAD_COND_INITIALIZER;

static unsigned long urmatorul_bilet = 0;
static unsigned long bilet_servit    = 0;
static int in_resursa      = 0;
static int culoare_curenta = ALB;

static void cere_resursa(int culoare)
{
    unsigned long bilet;

    pthread_mutex_lock(&mutex);
    bilet = urmatorul_bilet++;

    while (bilet != bilet_servit ||
           (in_resursa > 0 && culoare_curenta != culoare))
        pthread_cond_wait(&cond, &mutex);

    culoare_curenta = culoare;
    in_resursa++;
    bilet_servit++;

    pthread_cond_broadcast(&cond);
    pthread_mutex_unlock(&mutex);
}

static void elibereaza_resursa(void)
{
    pthread_mutex_lock(&mutex);
    in_resursa--;
    if (in_resursa == 0)
        pthread_cond_broadcast(&cond);
    pthread_mutex_unlock(&mutex);
}

static volatile int albi_in = 0, negri_in = 0, erori = 0;

static void foloseste_resursa(int id, int culoare)
{
    if (culoare == ALB) __sync_fetch_and_add(&albi_in, 1);
    else                __sync_fetch_and_add(&negri_in, 1);

    if (albi_in > 0 && negri_in > 0) {
        __sync_fetch_and_add(&erori, 1);
        printf("EROARE: alb si negru simultan in resursa!\n");
    }

    printf("Firul %2d (%-5s) foloseste resursa  [albi: %d, negri: %d]\n",
           id, nume_culoare[culoare], albi_in, negri_in);
    usleep(1000 * (10 + rand() % 40));

    if (culoare == ALB) __sync_fetch_and_sub(&albi_in, 1);
    else                __sync_fetch_and_sub(&negri_in, 1);
}

struct info_fir { int id; int culoare; };

static void *fir(void *arg)
{
    struct info_fir *f = (struct info_fir *)arg;
    int i;

    for (i = 0; i < NR_ACCESARI; i++) {
        usleep(1000 * (rand() % 50));

        printf("Firul %2d (%-5s) cere resursa\n", f->id, nume_culoare[f->culoare]);
        cere_resursa(f->culoare);
        foloseste_resursa(f->id, f->culoare);
        elibereaza_resursa();
        printf("Firul %2d (%-5s) a eliberat resursa\n", f->id, nume_culoare[f->culoare]);
    }
    return NULL;
}

int main(void)
{
    pthread_t fire[NR_FIRE];
    struct info_fir info[NR_FIRE];
    int i;

    srand((unsigned)time(NULL));

    for (i = 0; i < NR_FIRE; i++) {
        info[i].id = i;
        info[i].culoare = rand() % 2;
        pthread_create(&fire[i], NULL, fir, &info[i]);
    }
    for (i = 0; i < NR_FIRE; i++)
        pthread_join(fire[i], NULL);

    printf("\nToate firele au terminat. Erori de excludere: %d\n", erori);
    return 0;
}
