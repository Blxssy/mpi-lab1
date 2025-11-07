#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

static double rnd(void) {
    return (double)rand() / (double)RAND_MAX;
}

static unsigned long long count_hits(unsigned long long n) {
    unsigned long long hits = 0;
    unsigned long long i;
    for (i = 0; i < n; i++) {
        double x = 2.0 * rnd() - 1.0;
        double y = 2.0 * rnd() - 1.0;
        if (x * x + y * y <= 1.0) {
            hits++;
        }
    }
    return hits;
}

static void print_usage(const char* prog) {
    if (prog == NULL) prog = "mpi_pi";
    fprintf(stderr,
        "Usage:\n"
        "  mpirun -np P %s --algo [first|second|third] --total N [--chunk M] [--seed S]\n",
        prog);
}

int main(int argc, char** argv) {
    int rank, np;
    char algo[16] = "reduce";
    unsigned long long total = 10000000ULL;
    unsigned long long chunk = 1000000ULL;
    unsigned long long seed_arg = 0ULL;
    int i;

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &np);

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--algo") == 0 && i + 1 < argc) {
            strncpy(algo, argv[i + 1], 15);
            algo[15] = '\0';
            i++;
        } else if (strcmp(argv[i], "--total") == 0 && i + 1 < argc) {
            total = strtoull(argv[i + 1], NULL, 10);
            i++;
        } else if (strcmp(argv[i], "--chunk") == 0 && i + 1 < argc) {
            chunk = strtoull(argv[i + 1], NULL, 10);
            i++;
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed_arg = strtoull(argv[i + 1], NULL, 10);
            i++;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            if (rank == 0) print_usage(argv[0]);
            MPI_Finalize();
            return 0;
        } else {
            if (rank == 0) {
                fprintf(stderr, "Unknown arg: %s\n", argv[i]);
                print_usage(argv[0]);
            }
            MPI_Finalize();
            return 1;
        }
    }

    int len_algo = (int)strlen(algo);
    MPI_Bcast(&len_algo, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(algo, len_algo + 1, MPI_CHAR, 0, MPI_COMM_WORLD);
    MPI_Bcast(&total, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);
    MPI_Bcast(&chunk, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);
    MPI_Bcast(&seed_arg, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);

    unsigned long long base_seed;
    if (rank == 0) {
        if (seed_arg == 0ULL) {
            base_seed = (unsigned long long)time(NULL);
        } else {
            base_seed = seed_arg;
        }
    }
    MPI_Bcast(&base_seed, 1, MPI_UNSIGNED_LONG_LONG, 0, MPI_COMM_WORLD);

    unsigned int local_seed = (unsigned int)(base_seed + 12345ULL * (unsigned long long)(rank + 1));
    srand(local_seed);

    if (strcmp(algo, "first") == 0) {
        double t0, t1, secs, pi, err;
        unsigned long long hits = 0;

        if (rank == 0) {
            t0 = MPI_Wtime();
            hits = count_hits(total);
            t1 = MPI_Wtime();
            secs = t1 - t0;
            pi = 4.0 * (double)hits / (double)total;
            err = fabs(pi - M_PI);
            printf("first,%d,%llu,%.6f,%.12f,%.12f,\n",
                   np, total, secs, pi, err);
        }
        MPI_Finalize();
        return 0;
    }

    if (strcmp(algo, "second") == 0) {
        unsigned long long base = total / (unsigned long long)np;
        unsigned long long rem  = total % (unsigned long long)np;
        unsigned long long local_n;
        unsigned long long local_hits;
        unsigned long long total_hits = 0ULL;
        double t0, t1, secs, pi, err;

        if ((unsigned long long)rank < rem) {
            local_n = base + 1ULL;
        } else {
            local_n = base;
        }

        MPI_Barrier(MPI_COMM_WORLD);
        t0 = MPI_Wtime();

        local_hits = count_hits(local_n);

        MPI_Reduce(&local_hits, &total_hits, 1, MPI_UNSIGNED_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

        t1 = MPI_Wtime();

        if (rank == 0) {
            secs = t1 - t0;
            pi   = 4.0 * (double)total_hits / (double)total;
            err  = fabs(pi - M_PI);
            printf("second,%d,%llu,%.6f,%.12f,%.12f,\n",
                   np, total, secs, pi, err);
        }
        MPI_Finalize();
        return 0;
    }

    if (strcmp(algo, "third") == 0) {
        const int MASTER   = 0;
        const int TAG_REQ  = 1; /* воркер просит работу */
        const int TAG_WORK = 2; /* мастер высылает размер пакета */
        const int TAG_STOP = 3; /* мастер говорит "стоп" */
        const int TAG_RES  = 4; /* воркер шлёт частичный результат */

        if (np < 2) {
            if (rank == 0) {
                unsigned long long hits = count_hits(total);
                double pi  = 4.0 * (double)hits / (double)total;
                double err = fabs(pi - M_PI);
                printf("third,%d,%llu,%.6f,%.12f,%.12f,chunk=%llu\n",
                       np, total, 0.0, pi, err, chunk);
            }
            MPI_Finalize();
            return 0;
        }

        if (rank == MASTER) {
            unsigned long long assigned = 0ULL;
            unsigned long long total_hits = 0ULL;
            int stopped = 0;
            double t0, t1;

            MPI_Barrier(MPI_COMM_WORLD);
            t0 = MPI_Wtime();

            while (stopped < np - 1) {
                MPI_Status st;
                MPI_Probe(MPI_ANY_SOURCE, MPI_ANY_TAG, MPI_COMM_WORLD, &st);

                if (st.MPI_TAG == TAG_REQ) {
                    unsigned long long dummy;
                    MPI_Recv(&dummy, 1, MPI_UNSIGNED_LONG_LONG, st.MPI_SOURCE, TAG_REQ,
                             MPI_COMM_WORLD, MPI_STATUS_IGNORE);

                    if (assigned < total) {
                        unsigned long long left = total - assigned;
                        unsigned long long give;
                        if (left >= chunk) {
                            give = chunk;
                        } else {
                            give = left;
                        }
                        assigned += give;
                        MPI_Send(&give, 1, MPI_UNSIGNED_LONG_LONG, st.MPI_SOURCE, TAG_WORK, MPI_COMM_WORLD);
                    } else {
                        unsigned long long zero = 0ULL;
                        MPI_Send(&zero, 1, MPI_UNSIGNED_LONG_LONG, st.MPI_SOURCE, TAG_STOP, MPI_COMM_WORLD);
                        stopped++;
                    }
                } else if (st.MPI_TAG == TAG_RES) {
                    unsigned long long part = 0ULL;
                    MPI_Recv(&part, 1, MPI_UNSIGNED_LONG_LONG, st.MPI_SOURCE, TAG_RES,
                             MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                    total_hits += part;
                } else {
                    unsigned long long trash = 0ULL;
                    MPI_Recv(&trash, 1, MPI_UNSIGNED_LONG_LONG, st.MPI_SOURCE, st.MPI_TAG,
                             MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                }
            }

            t1 = MPI_Wtime();
            {
                double secs = t1 - t0;
                double pi   = 4.0 * (double)total_hits / (double)total;
                double err  = fabs(pi - M_PI);
                printf("third,%d,%llu,%.6f,%.12f,%.12f,chunk=%llu\n",
                       np, total, secs, pi, err, chunk);
            }
        } else {
            MPI_Barrier(MPI_COMM_WORLD);
            while (1) {
                unsigned long long one = 1ULL;
                unsigned long long jobs = 0ULL;
                MPI_Status st;

                MPI_Send(&one, 1, MPI_UNSIGNED_LONG_LONG, MASTER, TAG_REQ, MPI_COMM_WORLD);
                MPI_Recv(&jobs, 1, MPI_UNSIGNED_LONG_LONG, MASTER, MPI_ANY_TAG, MPI_COMM_WORLD, &st);

                if (st.MPI_TAG == TAG_STOP || jobs == 0ULL) {
                    break;
                }

                {
                    unsigned long long h = count_hits(jobs);
                    MPI_Send(&h, 1, MPI_UNSIGNED_LONG_LONG, MASTER, TAG_RES, MPI_COMM_WORLD);
                }
            }
        }

        MPI_Finalize();
        return 0;
    }

    if (rank == 0) {
        fprintf(stderr, "Unknown --algo value: %s\n", algo);
        print_usage(argv[0]);
    }
    MPI_Finalize();
    return 1;
}
