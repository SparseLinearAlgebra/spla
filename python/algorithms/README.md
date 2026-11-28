# Graph Algorithms with SPLA

This project provides a Python implementation of graph algorithms using the
sparse linear algebra primitives of SPLA (OpenCL-based: runs on a GPU, on CPU
via PoCL, or with a pure-CPU build).

The algorithms are tested in [`../tests/`](../tests/) against classic
(pure-Python) reference implementations; see the development instructions in
[`../README.md`](../README.md).

---

## Supported Algorithms

| Algorithm | Flag |
|-----------|------|
| BFS (Breadth-First Search) | `--algo bfs` |
| SSSP (Single-Source Shortest Paths) | `--algo sssp` |
| PageRank | `--algo pr` |
| Triangle Counting | `--algo tc` |

---

## Usage

```text
usage: main_spla.py [-h] --algo {bfs,sssp,pr,tc} [-m MATRIX] [-v VECTORS]
                    [-o OUTPUT] [-s START] [-a ALPHA] [-e EPS]

options:
  -h, --help            show this help message and exit
  --algo {bfs,sssp,pr,tc}
                        Algorithm to run: bfs - Breadth-First Search, sssp -
                        Single-Source Shortest Paths, pr - PageRank, tc -
                        Triangle Counting
  -m, --matrix MATRIX   Path to graph in Matrix Market format (.mtx)
  -v, --vectors VECTORS
                        Path to graph in vectors format (.txt)
  -o, --output OUTPUT   Output file path
  -s, --start START     Start vertex(default: 0)
  -a, --alpha ALPHA     Damping factor(default: 0.85)
  -e, --eps EPS         Convergence tolerance(default: 1e-4)
```

---

## Examples

```bash
# BFS (vectors format; graph.txt ships with this directory)
python main_spla.py --algo bfs -v graph.txt -s 0 -o bfs_result.txt

# SSSP
python main_spla.py --algo sssp -v graph.txt -s 0 -o sssp_result.txt

# PageRank
python main_spla.py --algo pr -v graph.txt -a 0.85 -e 1e-6 -o pr_result.txt

# Triangle Counting (Matrix Market format)
python main_spla.py --algo tc -m ../tests/data/undirected.mtx -o tc_result.txt
```

---

## Input format

Two options:

- `-v graph.txt` — vectors format, **0-based** indices
- `-m graph.mtx` — Matrix Market format, **1-based** indices per the
  specification (converted to 0-based on load); see
  [https://sparse.tamu.edu/](https://sparse.tamu.edu/)

Both readers assume a **square** graph: the size `n` is taken as the largest
index (or matrix dimension) seen, and an `n x n` matrix is built.

### graph.txt (vectors format)

Three lines of space-separated numbers: row indices, column indices, values.

```text
0 1 2      # I: source vertex indices
1 2 0      # J: target vertex indices
5 3 2      # V: edge weights
```

### graph.mtx (Matrix Market)

```text
%%MatrixMarket matrix coordinate real general
4 4 4
1 2 1.0
2 3 2.0
3 4 3.0
4 1 4.0
```

---

## Directed graphs

The frontier-based algorithms (`bfs`, `sssp`) advance the frontier with either
a **push** step (vector-matrix product) or a **pull** step (matrix-vector
product); in the default `push_pull` mode the cheaper one is picked per
iteration by frontier density.

The push step follows directed edges correctly, but the pull step walks each
edge `i -> j` backwards (it updates `i` from `j` via the entry `A[i, j]`), so
it is only correct for **undirected** (symmetric) graphs.

- **Undirected graphs:** all propagation modes work.
- **Directed graphs:** use push-only propagation. `main_spla.py` already does
  this for the vectors format; for the Matrix Market format the default
  `push_pull` mode is used, so directed graphs should be converted to the
  vectors format (or the call changed to `push_only=True`).
