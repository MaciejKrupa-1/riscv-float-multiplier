#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>

#define A1_FILE  "/proc/sykom/a1krma"
#define A2_FILE  "/proc/sykom/a2krma"
#define CT_FILE  "/proc/sykom/ctkrma"
#define RES_FILE "/proc/sykom/rekrma"
#define ST_FILE  "/proc/sykom/stkrma"

#define MAX_BUF 256

struct test_case {
    const char *a;
    const char *b;
    const char *expected;
};

int run_test(int fd_a1, int fd_a2, int fd_ct, int fd_res, int fd_st,
             const char *a, const char *b, const char *expected, int num) {
    char buf[MAX_BUF];
    int n;

    lseek(fd_a1, 0, SEEK_SET);
    int w1 = write(fd_a1, a, strlen(a));
    if (w1 < 0) {
        printf("Test %2d: %s * %s => BLAD ZAPISU a1: %d\n", num, a, b, errno);
        printf("  Oczekiwano: %s\n", expected);
        return -1;
    }

    lseek(fd_a2, 0, SEEK_SET);
    int w2 = write(fd_a2, b, strlen(b));
    if (w2 < 0) {
        printf("Test %2d: %s * %s => BLAD ZAPISU a2: %d\n", num, a, b, errno);
        printf("  Oczekiwano: %s\n", expected);
        return -1;
    }

    lseek(fd_ct, 0, SEEK_SET);
    write(fd_ct, "1", 1);
    usleep(50000);
    lseek(fd_res, 0, SEEK_SET);
    n = read(fd_res, buf, MAX_BUF);
    if (n > 0) buf[n] = '\0';
    else {
        printf("Test %2d: BLAD ODCZYTU\n", num);
        return -1;
    }

    printf("Test %2d: %s * %s\n", num, a, b);
    printf("  Wynik:   %s", buf);
    printf("  Idealny: %s\n", expected);

    return 0;
}

int main(void) {
    int fd_a1  = open(A1_FILE,  O_WRONLY);
    int fd_a2  = open(A2_FILE,  O_WRONLY);
    int fd_ct  = open(CT_FILE,  O_WRONLY);
    int fd_res = open(RES_FILE, O_RDONLY);
    int fd_st  = open(ST_FILE,  O_RDONLY);

    if (fd_a1<0 || fd_a2<0 || fd_ct<0 || fd_res<0 || fd_st<0) {
        printf("Blad otwarcia plikow PROCFS\n");
        return 1;
    }

    struct test_case tests[] = {
        // 10 testow — male liczby
        {"1.0e0",   "1.0e0",   "1.00e+0"},
        {"2.0e0",   "3.0e0",   "6.00e+0"},
        {"5.0e-1",  "7.0e0",   "3.500e+0"},
        {"9.0e0",   "9.0e1",   "8.100e+2"},
        {"1.1e0",   "1.2e-1",  "1.32e-1"},
        {"3.3e0",   "2.1e0",   "6.93e+0"},
        {"7.7e1",   "8.8e0",   "6.776e+2"},
        {"4.4e0",   "5.5e0",   "2.420e+1"},
        {"6.6e1",   "3.3e-2",  "2.178e+0"},
        {"9.9e0",   "1.1e0",   "1.089e+1"},
        // 10 testow — srednie liczby
        {"1.23e3",  "4.56e3",  "5.6088e+6"},
        {"7.89e4",  "1.23e4",  "9.7047e+8"},
        {"3.14e5",  "2.71e5",  "8.5094e+10"},
        {"5.55e6",  "4.44e6",  "2.46420e+13"},
        {"8.88e7",  "1.11e7",  "9.8568e+14"},
        {"2.22e8",  "3.33e8",  "7.3926e+16"},
        {"6.66e9",  "7.77e9",  "5.17482e+19"},
        {"1.11e10", "9.99e10", "1.10889e+21"},
        {"4.32e11", "1.23e11", "5.3136e+22"},
        {"9.87e12", "6.54e12", "6.45498e+25"},
        // 10 testow — duze liczby
        {"8.388e6",  "1.453e0",   "1.2187764e+7"},
        {"8.388e-8", "2.123e12",  "1.7807724e+5"},
        {"7.999e7",  "1.232e2",   "9.854768e+9"},
        {"8.000e-8", "1.314e1",   "1.0512e-6"},
        {"8.388e1",  "3.132e-3",  "2.6271216e-1"},
        {"8.388e15", "1.0e-1",    "8.388e+14"},
        {"4.194e6",  "2.232e33",  "9.361008e+39"},
        {"8.388e10", "8.388e6",   "7.0358544e+17"},
        {"6.000e-6", "1.421e-1",  "8.526e-7"},
        {"8.388e16", "3.032e-4",  "2.5432416e+13"},
        // 10 testow — ujemne eksponenty
        {"1.0e-1",   "1.0e-1",   "1.00e-2"},
        {"3.14e-3",  "2.71e-3",  "8.5094e-6"},
        {"5.5e-5",   "2.2e-5",   "1.21e-9"},
        {"9.9e-7",   "1.1e-7",   "1.089e-13"},
        {"1.23e-9",  "4.56e-9",  "5.6088e-18"},
        {"7.77e-11", "3.33e-11", "2.58741e-21"},
        {"8.88e-13", "1.11e-13", "9.8568e-26"},
        {"2.22e-15", "3.33e-15", "7.3926e-30"},
        {"6.66e-17", "7.77e-17", "5.17482e-33"},
        {"1.0e-20",  "1.0e-20",  "1.00e-40"},
        // 10 testow — mieszane znaki
        {"-1.0e0",  "1.0e0",    "-1.00e+0"},
        {"1.0e0",   "-1.0e0",   "-1.00e+0"},
        {"-2.0e0",  "-3.0e0",   "6.00e+0"},
        {"-3.14e4", "2.8993e2", "-9.103802e+6"},
        {"-1.5e3",  "-2.5e2",   "3.75e+5"},
        {"-9.9e-5", "1.1e-3",   "-1.089e-7"},
        {"-7.7e4",  "-8.8e4",   "6.776e+9"},
        {"-5.5e3",  "6.6e3",    "-3.630e+7"},
        {"3.3e2",   "-4.4e2",   "-1.452e+5"},
        {"-1.23e6", "-4.56e6",  "5.6088e+12"},
        // 10 testow — blisko granicy normalizacji
        {"8.388607e6",   "3.123123213332e0",  "2.6198653249219308524e+7"},
        {"8.388607e-6",  "2.21321321e11",     "1.856577582589847e+6"},
        {"4.194304e6",   "2.0e0",             "8.388608e+6"},
        {"8.388607e8",   "1.000001e0",        "8.388615388607e+8"},
        {"1.677722e7",   "1.98632121e-12",    "3.33249479308362e-5"},
        {"8.388607e5",   "1.2321e7",          "1.03356026847e+13"},
        {"8.388607e6",   "9.9999e-1",         "8.38852311393e+6"},
        {"1.2131230e-1", "8.388607e6",        "1.01764120896610e+6"},
        {"1.0213123e22", "4.194304e6",        "4.2836942651392e+28"},
        {"8.388607e6",   "2.000002321321e-2", "1.6777233472649589847e+5"},
        // 5 testów — bledne dane wejsciowe
        {"abc",     "1.0e0",   "BLAD: brak formatu naukowego"},
        {"1.0",     "1.0e0",   "BLAD: brak eksponenty"},
        {"1.0e0",   "xyz",     "BLAD: niepoprawne znaki"},
        {"1.0e0",   "1.0",     "BLAD: brak eksponenty"},
        {"0.05e0",   "2.0e2",     "BLAD: zero na początku"},
    };

    int num_tests = sizeof(tests) / sizeof(tests[0]);
    for (int i = 0; i < num_tests; i++)
        run_test(fd_a1, fd_a2, fd_ct, fd_res, fd_st,
                 tests[i].a, tests[i].b, tests[i].expected, i+1);

    close(fd_a1); close(fd_a2); close(fd_ct);
    close(fd_res); close(fd_st);
    return 0;
}
