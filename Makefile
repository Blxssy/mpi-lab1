MPICC  ?= /opt/homebrew/opt/open-mpi/bin/mpicc
MPIRUN ?= /opt/homebrew/opt/open-mpi/bin/mpirun
CFLAGS ?= -std=c11 -O3 -Wall -Wextra -Wno-unused-parameter
PY     ?= python3
RUNFLAGS ?= --oversubscribe

SRC1 := task1.c
SRC2 := task2.c
SRC3 := task3.c
BIN1 := task1
BIN2 := task2
BIN3 := task3

TOTAL   ?= 10000000
CHUNK   ?= 1000000
SEED    ?= 0
NP_LIST ?= 1 2 3 4 5 6 7 8

M ?= 4096
N ?= 4096
NP_LIST2 ?= 1 2 4 8
NPQ_LIST ?= 1 4 9 16

N3 ?= 2048
NPQ_LIST3 ?= 1 4 9 16

PLOT_DIR_TASK1 := plots/task1
PLOT_DIR_TASK2 := plots/task2
PLOT_DIR_TASK3 := plots/task3

.ONESHELL:
SHELL := /bin/bash
.SILENT:

.PHONY: all build clean help \
        run1-first run1-second run1-third bench1 plot-task1 \
        run2-row run2-col run2-block bench2 plot-task2 \
        run3 bench3 plot-task3 \
        bench-all plots-all

# ====== Build ======
all: build
build: $(BIN1) $(BIN2) $(BIN3)

$(BIN1): $(SRC1)
	$(MPICC) $(CFLAGS) $< -o $@

$(BIN2): $(SRC2)
	$(MPICC) $(CFLAGS) $< -o $@

$(BIN3): $(SRC3)
	$(MPICC) $(CFLAGS) $< -o $@

clean:
	rm -rf $(BIN1) $(BIN2) $(BIN3) \
	      results_task1.csv results_task2_row.csv results_task2_col.csv results_task2_block.csv results_task3.csv \
	      plots
	echo "✓ cleaned"

run1-first: $(BIN1)
	$(MPIRUN) -np 1 ./$(BIN1) --algo first  --total $(TOTAL) --seed $(SEED)

run1-second: $(BIN1)
	$(MPIRUN) -np 4 ./$(BIN1) --algo second  --total $(TOTAL) --seed $(SEED)

run1-third: $(BIN1)
	$(MPIRUN) -np 4 ./$(BIN1) --algo third --total $(TOTAL) --chunk $(CHUNK) --seed $(SEED)

bench1: $(BIN1)
	echo "algo,np,total_samples,seconds,pi,abs_error,extra" > results_task1.csv
	$(MPIRUN) -np 1 ./$(BIN1) --algo first --total $(TOTAL) --seed $(SEED) >> results_task1.csv

	for p in $(NP_LIST); do \
	  $(MPIRUN) -np $$p ./$(BIN1) --algo second --total $(TOTAL) --seed $(SEED) >> results_task1.csv ; \
	done

	for p in $(NP_LIST); do \
	  $(MPIRUN) -np $$p ./$(BIN1) --algo third --total $(TOTAL) --chunk $(CHUNK) --seed $(SEED) >> results_task1.csv ; \
	done
	echo "✓ results_task1.csv готов"

plot-task1: bench1 plots_task1.py
	mkdir -p $(PLOT_DIR_TASK1)
	$(PY) plots_task1.py --outdir $(PLOT_DIR_TASK1)

run2-row: $(BIN2)
	$(MPIRUN) -np 4 ./$(BIN2) --mode row --m $(M) --n $(N)

run2-col: $(BIN2)
	$(MPIRUN) -np 4 ./$(BIN2) --mode col --m $(M) --n $(N)

run2-block: $(BIN2)
	$(MPIRUN) -np 4 ./$(BIN2) --mode block --m $(M) --n $(N)

bench2: $(BIN2)
	echo "mode,np,M,N,seconds" > results_task2_row.csv
	for p in $(NP_LIST2); do \
	  out=`$(MPIRUN) $(RUNFLAGS) -np $$p ./$(BIN2) --mode row --m $(M) --n $(N)`; \
	  echo "$$out" | awk -F'=' -v m=row -v p=$$p -v M=$(M) -v N=$(N) \
	    '/[Tt]ime\(s\)=/{printf "%s,%d,%d,%d,%.9f\n", m, p, M, N, $$NF+0}' >> results_task2_row.csv; \
	done

	echo "mode,np,M,N,seconds" > results_task2_col.csv
	for p in $(NP_LIST2); do \
	  out=`$(MPIRUN) $(RUNFLAGS) -np $$p ./$(BIN2) --mode col --m $(M) --n $(N)`; \
	  echo "$$out" | awk -F'=' -v m=col -v p=$$p -v M=$(M) -v N=$(N) \
	    '/[Tt]ime\(s\)=/{printf "%s,%d,%d,%d,%.9f\n", m, p, M, N, $$NF+0}' >> results_task2_col.csv; \
	done

	echo "mode,np,M,N,seconds" > results_task2_block.csv
	for p in $(NPQ_LIST); do \
	  out=`$(MPIRUN) $(RUNFLAGS) -np $$p ./$(BIN2) --mode block --m $(M) --n $(N)` || true; \
	  echo "$$out" | awk -F'=' -v m=block -v p=$$p -v M=$(M) -v N=$(N) \
	    '/[Tt]ime\(s\)=/{printf "%s,%d,%d,%d,%.9f\n", m, p, M, N, $$NF+0}' >> results_task2_block.csv; \
	done
	echo "✓ results_task2_*.csv готовы"


plot-task2: bench2 plots_task2.py
	mkdir -p $(PLOT_DIR_TASK2)
	$(PY) plots_task2.py --outdir $(PLOT_DIR_TASK2)

run3: $(BIN3)
	$(MPIRUN) -np 4 ./$(BIN3) --n $(N3)

bench3: $(BIN3)
	echo "np,N,seconds" > results_task3.csv
	out=`$(MPIRUN) $(RUNFLAGS) -np 1 ./$(BIN3) --n $(N3)`; \
	echo "$$out" | awk -F'=' -v p=1 -v N=$(N3) \
	  '/time\(s\)=/{printf "%d,%d,%.9f\n", p, N, $$NF+0}' >> results_task3.csv
	for p in $(NPQ_LIST3); do \
	  out=`$(MPIRUN) $(RUNFLAGS) -np $$p ./$(BIN3) --n $(N3)` || true; \
	  echo "$$out" | awk -F'=' -v p=$$p -v N=$(N3) \
	    '/time\(s\)=/{printf "%d,%d,%.9f\n", p, N, $$NF+0}' >> results_task3.csv; \
	done
	echo "✓ results_task3.csv готов"

plot-task3: bench3 plots_task3.py
	mkdir -p $(PLOT_DIR_TASK3)
	$(PY) plots_task3.py --outdir $(PLOT_DIR_TASK3)

bench-all: bench1 bench2 bench3
plots-all: plot-task1 plot-task2 plot-task3
