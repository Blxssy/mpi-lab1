#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static double rnd() {
    return 2.0 * ((double)rand() / (double)RAND_MAX) - 1.0;
}

int main(int argc, char **argv) {
    int rank, size;

    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    char mode[16] = "row";
    int M = 4096;
    int N = 4096;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            strncpy(mode, argv[i+1], 15);
            mode[15] = '\0';
            i++;
        } else if (strcmp(argv[i], "--m") == 0 && i + 1 < argc) {
            M = atoi(argv[i+1]); i++;
        } else if (strcmp(argv[i], "--n") == 0 && i + 1 < argc) {
            N = atoi(argv[i+1]); i++;
        }
    }

    int mode_len = (int)strlen(mode);
    MPI_Bcast(&mode_len, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(mode, mode_len + 1, MPI_CHAR, 0, MPI_COMM_WORLD);
    MPI_Bcast(&M, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&N, 1, MPI_INT, 0, MPI_COMM_WORLD);

    srand(1234 + 1000 * rank);

    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();

    if (strcmp(mode, "row") == 0) {
        int base = M / size;
        int rem  = M % size;
        int local_rows;
        if (rank < rem) local_rows = base + 1;
        else            local_rows = base;

        double *A = (double*)malloc((size_t)local_rows * (size_t)N * sizeof(double));
        for (long long i = 0; i < (long long)local_rows * N; i++) {
            A[i] = rnd();
        }

        double *x = (double*)malloc((size_t)N * sizeof(double));
        if (rank == 0) {
            for (int j = 0; j < N; j++) x[j] = rnd();
        }
        MPI_Bcast(x, N, MPI_DOUBLE, 0, MPI_COMM_WORLD);

        double *y_local = (double*)calloc((size_t)local_rows, sizeof(double));
        for (int i = 0; i < local_rows; i++) {
            double sum = 0.0;
            for (int j = 0; j < N; j++) {
                sum += A[(size_t)i * N + j] * x[j];
            }
            y_local[i] = sum;
        }

        double *y_full = NULL;
        int *counts = NULL;
        int *displs = NULL;
        if (rank == 0) {
            y_full = (double*)malloc((size_t)M * sizeof(double));
            counts = (int*)malloc((size_t)size * sizeof(int));
            displs = (int*)malloc((size_t)size * sizeof(int));

            for (int r = 0; r < size; r++) {
                int rows = base + (r < rem ? 1 : 0);
                counts[r] = rows;
            }
            int off = 0;
            for (int r = 0; r < size; r++) {
                displs[r] = off;
                off += counts[r];
            }
        }

        MPI_Gatherv(y_local, local_rows, MPI_DOUBLE,
                    y_full, counts, displs, MPI_DOUBLE,
                    0, MPI_COMM_WORLD);

        double t1 = MPI_Wtime();
        if (rank == 0) {
            printf("Mode=row M=%d N=%d\n", M, N);
            printf("Time(s)=%.6f\n", t1 - t0);
        }

        free(A); free(x); free(y_local);
        if (rank == 0) { free(y_full); free(counts); free(displs); }
    }

    else if (strcmp(mode, "col") == 0) {
        int base = N / size;
        int rem  = N % size;
        int local_cols;
        if (rank < rem) local_cols = base + 1;
        else            local_cols = base;

        double *A = (double*)malloc((size_t)M * (size_t)local_cols * sizeof(double));
        for (long long i = 0; i < (long long)M * local_cols; i++) {
            A[i] = rnd();
        }

        double *x_part = (double*)malloc((size_t)local_cols * sizeof(double));
        for (int j = 0; j < local_cols; j++) {
            x_part[j] = rnd();
        }

        double *y_part = (double*)calloc((size_t)M, sizeof(double));
        for (int j = 0; j < local_cols; j++) {
            double xj = x_part[j];
            for (int i = 0; i < M; i++) {
                y_part[i] += A[(size_t)i * local_cols + j] * xj;
            }
        }

        double *y_full = NULL;
        if (rank == 0) {
            y_full = (double*)calloc((size_t)M, sizeof(double));
        }
        MPI_Reduce(y_part, y_full, M, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);

        double t1 = MPI_Wtime();
        if (rank == 0) {
            printf("Mode=col M=%d N=%d\n", M, N);
            printf("Time(s)=%.6f\n", t1 - t0);
        }

        free(A); free(x_part); free(y_part);
        if (rank == 0) free(y_full);
    }

    else if (strcmp(mode, "block") == 0) {
        int q = (int)lround(sqrt((double)size));
        if (q * q != size) {
            if (rank == 0) fprintf(stderr, "ERROR: P must be a perfect square\n");
            MPI_Abort(MPI_COMM_WORLD, 1);
        }
        if (M % q != 0 || N % q != 0) {
            if (rank == 0) fprintf(stderr, "ERROR: M,N must be divisible by sqrt(P)\n");
            MPI_Abort(MPI_COMM_WORLD, 2);
        }

        int dims[2] = { q, q };
        int periods[2] = { 0, 0 };
        MPI_Comm grid;
        MPI_Cart_create(MPI_COMM_WORLD, 2, dims, periods, 1, &grid);

        int coords[2];
        MPI_Cart_coords(grid, rank, 2, coords);
        int r = coords[0];
        int c = coords[1];

        MPI_Comm rowComm, colComm;
        int remain[2];

        remain[0] = 0; remain[1] = 1;
        MPI_Cart_sub(grid, remain, &rowComm);

        remain[0] = 1; remain[1] = 0;
        MPI_Cart_sub(grid, remain, &colComm);

        int mb = M / q;
        int nb = N / q;

        double *A = (double*)malloc((size_t)mb * (size_t)nb * sizeof(double));
        for (long long i = 0; i < (long long)mb * nb; i++) {
            A[i] = rnd();
        }

        double *x_blk = (double*)malloc((size_t)nb * sizeof(double));
        if (r == 0) {
            for (int j = 0; j < nb; j++) x_blk[j] = rnd();
        }
        MPI_Bcast(x_blk, nb, MPI_DOUBLE, 0, colComm);

        double *y_block = (double*)calloc((size_t)mb, sizeof(double));
        for (int i = 0; i < mb; i++) {
            double sum = 0.0;
            for (int j = 0; j < nb; j++) {
                sum += A[(size_t)i * nb + j] * x_blk[j];
            }
            y_block[i] = sum;
        }

        double *y_row = (double*)calloc((size_t)mb, sizeof(double));
        MPI_Reduce(y_block, y_row, mb, MPI_DOUBLE, MPI_SUM, 0, rowComm);

        int root_rank;
        int root_coords[2] = {0, 0};
        MPI_Cart_rank(grid, root_coords, &root_rank);

        double *y_full = NULL;
        if (rank == root_rank) {
            y_full = (double*)malloc((size_t)M * sizeof(double));
        }

        if (c == 0) {
            if (rank == root_rank) {
                memcpy(y_full, y_row, (size_t)mb * sizeof(double));
                for (int rr = 1; rr < q; rr++) {
                    int src_rank;
                    int src_coords[2] = { rr, 0 };
                    MPI_Cart_rank(grid, src_coords, &src_rank);

                    MPI_Recv(y_full + rr * (size_t)mb, mb, MPI_DOUBLE,
                             src_rank, 777, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                }
            } else {
                MPI_Send(y_row, mb, MPI_DOUBLE, root_rank, 777, MPI_COMM_WORLD);
            }
        }

        double t1 = MPI_Wtime();
        if (rank == root_rank) {
            printf("Mode=block M=%d N=%d P=%d\n", M, N, size);
            printf("Time(s)=%.6f\n", t1 - t0);
        }

        free(A); free(x_blk); free(y_block); free(y_row);
        if (rank == root_rank) free(y_full);
        MPI_Comm_free(&rowComm);
        MPI_Comm_free(&colComm);
        MPI_Comm_free(&grid);
    }

    else {
        if (rank == 0) {
            fprintf(stderr, "Unknown --mode (use row|col|block)\n");
        }
        MPI_Abort(MPI_COMM_WORLD, 3);
    }

    MPI_Finalize();
    return 0;
}
