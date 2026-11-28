"""Graph loaders for the spla algorithm examples.

Two on-disk formats are supported:
- Matrix Market (.mtx), read via scipy.io.mmread;
- "vectors" text format: three lines of space-separated numbers —
  row indices, column indices, values.
"""

from scipy.io import mmread

from pyspla import FLOAT, INT, Matrix


def sort_by_ij(I, J, V):
    """Sort COO triplets by (row, column) and return them as (I, J, V) lists."""
    return map(list, zip(*sorted(zip(I, J, V))))


def read_spla(filepath, dtype=FLOAT, unit_weights=False):
    """Read a square graph from a Matrix Market file into a spla Matrix.

    Args:
        filepath: path to the .mtx file.
        dtype: element type of the result (INT or FLOAT).
        unit_weights: replace all edge weights with 1.

    Returns:
        An n x n spla Matrix, where n is the largest dimension in the file.
    """
    coo = mmread(filepath).tocoo()
    n = int(max(coo.shape))
    rows = coo.row.astype(int).tolist()
    cols = coo.col.astype(int).tolist()
    if unit_weights:
        vals = [1] * len(rows) if dtype == INT else [1.0] * len(rows)
    else:
        vals = coo.data.astype(float).tolist()
        if dtype == INT:
            vals = [int(v) for v in vals]
    rows, cols, vals = sort_by_ij(rows, cols, vals)
    return Matrix.from_lists(rows, cols, vals, shape=(n, n), dtype=dtype)


def read_vectors_spla(filepath, dtype=FLOAT):
    """Read a square graph from the 3-line vectors format into a spla Matrix.

    The file contains three lines: row indices, column indices, values.
    The size n is inferred as max(index) + 1.

    Args:
        filepath: path to the vectors file.
        dtype: element type of the result (INT or FLOAT).

    Returns:
        An n x n spla Matrix.
    """
    with open(filepath) as f:
        I = list(map(int, f.readline().split()))
        J = list(map(int, f.readline().split()))
        V = list(map(float, f.readline().split()))
    if dtype == INT:
        V = [int(v) for v in V]
    n = max(max(I), max(J)) + 1
    I, J, V = sort_by_ij(I, J, V)
    return Matrix.from_lists(I, J, V, shape=(n, n), dtype=dtype)


def read_mtx_pr_spla(file_path, alpha=0.85):
    """Build the PageRank contribution matrix from a Matrix Market file.

    Each unit-weight edge i -> j becomes A[i, j] = alpha / out_deg(i).

    Args:
        file_path: path to the .mtx file.
        alpha: damping factor.

    Returns:
        An n x n FLOAT spla Matrix.
    """
    coo = mmread(file_path).tocoo()
    n = int(max(coo.shape))
    rows = coo.row.astype(int).tolist()
    cols = coo.col.astype(int).tolist()
    out_deg = [0] * n
    for i in rows:
        out_deg[i] += 1
    weights = [alpha / out_deg[i] if out_deg[i] > 0 else 0.0 for i in rows]
    rows, cols, weights = sort_by_ij(rows, cols, weights)
    return Matrix.from_lists(rows, cols, weights, shape=(n, n), dtype=FLOAT)


def read_vectors_pr_spla(file_path, alpha=0.85):
    """Build the PageRank contribution matrix from the 3-line vectors format.

    Each unit-weight edge i -> j becomes A[i, j] = alpha / out_deg(i).

    Args:
        file_path: path to the vectors file.
        alpha: damping factor.

    Returns:
        An n x n FLOAT spla Matrix.
    """
    with open(file_path) as f:
        I = list(map(int, f.readline().split()))
        J = list(map(int, f.readline().split()))
    n = max(max(I), max(J)) + 1
    out_deg = [0] * n
    for i in I:
        out_deg[i] += 1
    V = [alpha / out_deg[i] if out_deg[i] > 0 else 0.0 for i in I]
    I, J, V = sort_by_ij(I, J, V)
    return Matrix.from_lists(I, J, V, shape=(n, n), dtype=FLOAT)
