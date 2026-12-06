#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define NR_FIRE        10
#define NR_ACCESARI    5

enum culoare { ALB = 0, NEGRU = 1 };
static const char *nume_culoare[] = { "ALB", "NEGRU" };

static CRITICAL_SECTION   sectiune;
static CONDITION_VARIABLE cond;

static unsigned long urmatorul_bilet = 0;
static unsigned long bilet_servit    = 0;
static int in_resursa      = 0;
static int culoare_curenta = ALB;

static void cere_resursa(int culoare)
{
    unsigned long bilet;

    EnterCriticalSection(&sectiune);
    bilet = urmatorul_bilet++;

    while (bilet != bilet_servit ||
           (in_resursa > 0 && culoare_curenta != culoare))
        SleepConditionVariableCS(&cond, &sectiune, INFINITE);

    culoare_curenta = culoare;
    in_resursa++;
    bilet_servit++;

    WakeAllConditionVariable(&cond);
    LeaveCriticalSection(&sectiune);
}

static void elibereaza_resursa(void)
{
    EnterCriticalSection(&sectiune);
    in_resursa--;
    if (in_resursa == 0)
        WakeAllConditionVariable(&cond);
    LeaveCriticalSection(&sectiune);
}

static volatile LONG albi_in = 0, negri_in = 0, erori = 0;

static void foloseste_resursa(int id, int culoare)
{
    if (culoare == ALB) InterlockedIncrement(&albi_in);
    else                InterlockedIncrement(&negri_in);

    if (albi_in > 0 && negri_in > 0) {
        InterlockedIncrement(&erori);
        printf("EROARE: alb si negru simultan in resursa!\n");
    }

    printf("Firul %2d (%-5s) foloseste resursa  [albi: %ld, negri: %ld]\n",
           id, nume_culoare[culoare], albi_in, negri_in);
    Sleep(10 + rand() % 40);

    if (culoare == ALB) InterlockedDecrement(&albi_in);
    else                InterlockedDecrement(&negri_in);
}

struct info_fir { int id; int culoare; };

static DWORD WINAPI fir(LPVOID arg)
{
    struct info_fir *f = (struct info_fir *)arg;
    int i;

    for (i = 0; i < NR_ACCESARI; i++) {
        Sleep(rand() % 50);

        printf("Firul %2d (%-5s) cere resursa\n", f->id, nume_culoare[f->culoare]);
        cere_resursa(f->culoare);
        foloseste_resursa(f->id, f->culoare);
        elibereaza_resursa();
        printf("Firul %2d (%-5s) a eliberat resursa\n", f->id, nume_culoare[f->culoare]);
    }
    return 0;
}

int main(void)
{
    HANDLE fire[NR_FIRE];
    struct info_fir info[NR_FIRE];
    int i;

    srand((unsigned)time(NULL));
    InitializeCriticalSection(&sectiune);
    InitializeConditionVariable(&cond);

    for (i = 0; i < NR_FIRE; i++) {
        info[i].id = i;
        info[i].culoare = rand() % 2;
        fire[i] = CreateThread(NULL, 0, fir, &info[i], 0, NULL);
    }
    WaitForMultipleObjects(NR_FIRE, fire, TRUE, INFINITE);

    for (i = 0; i < NR_FIRE; i++)
        CloseHandle(fire[i]);
    DeleteCriticalSection(&sectiune);

    printf("\nToate firele au terminat. Erori de excludere: %d\n", (int)erori);
    return 0;
}
