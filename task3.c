#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

static inline void shift_left(MPI_Comm row, double *blk, int b, int src, int dst){
    MPI_Sendrecv_replace(blk, b*b, MPI_DOUBLE, dst, 0, src, 0, row, MPI_STATUS_IGNORE);
}
static inline void shift_up(MPI_Comm col, double *blk, int b, int src, int dst){
    MPI_Sendrecv_replace(blk, b*b, MPI_DOUBLE, dst, 1, src, 1, col, MPI_STATUS_IGNORE);
}

int main(int argc, char **argv){
    MPI_Init(&argc,&argv);
    int rank,size; MPI_Comm_rank(MPI_COMM_WORLD,&rank); MPI_Comm_size(MPI_COMM_WORLD,&size);

    int N=2048;
    for (int i=1;i<argc;i++) if(!strcmp(argv[i],"--n") && i+1<argc) N=atoi(argv[++i]);

    int q = (int)lround(sqrt((double)size));
    if (q*q!=size){ if(rank==0) fprintf(stderr,"P must be a perfect square\n"); MPI_Abort(MPI_COMM_WORLD,1); }
    if (N%q){ if(rank==0) fprintf(stderr,"N must be divisible by sqrt(P)\n"); MPI_Abort(MPI_COMM_WORLD,2); }

    int dims[2]={q,q}, periods[2]={1,1};
    MPI_Comm grid; MPI_Cart_create(MPI_COMM_WORLD,2,dims,periods,1,&grid);
    int coords[2]; MPI_Cart_coords(grid,rank,2,coords); int r=coords[0], c=coords[1];

    MPI_Comm rowComm, colComm; int remain[2];
    remain[0]=0; remain[1]=1; MPI_Cart_sub(grid, remain, &rowComm);
    remain[0]=1; remain[1]=0; MPI_Cart_sub(grid, remain, &colComm);

    int left,right,up,down;
    MPI_Cart_shift(rowComm,0,1,&left,&right);
    MPI_Cart_shift(colComm,0,1,&up,&down);

    int b = N/q;
    unsigned s = 777u + (unsigned)rank;
    double *A=(double*)malloc((size_t)b*b*sizeof(double));
    double *B=(double*)malloc((size_t)b*b*sizeof(double));
    double *C=(double*)calloc((size_t)b*b,sizeof(double));

    for (long long i=0;i<(long long)b*b;i++){
        s=1664525u*s+1013904223u; A[i]=((double)s/2147483648.0)-1.0;
        s=1664525u*s+1013904223u; B[i]=((double)s/2147483648.0)-1.0;
    }

    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();

    for (int i=0;i<r;i++) shift_left(rowComm, A, b, left, right);
    for (int j=0;j<c;j++) shift_up  (colComm, B, b, up, down);

    for (int step=0; step<q; step++){
        for (int i=0;i<b;i++){
            for (int k=0;k<b;k++){
                double aik = A[i*(size_t)b + k];
                double *Ci = &C[i*(size_t)b];
                for (int j=0;j<b;j++) Ci[j] += aik * B[k*(size_t)b + j];
            }
        }
        shift_left(rowComm, A, b, left, right);
        shift_up  (colComm, B, b, up, down);
    }

    double t1 = MPI_Wtime();

    int root; int z[2]={0,0}; MPI_Cart_rank(grid, z, &root);
    if (rank==root) {
        printf("Cannon N=%d P=%d time(s)=%.6f\n", N, size, t1 - t0);
    }

    free(A); free(B); free(C);
    MPI_Comm_free(&rowComm); MPI_Comm_free(&colComm); MPI_Comm_free(&grid);
    MPI_Finalize();
    return 0;
}
