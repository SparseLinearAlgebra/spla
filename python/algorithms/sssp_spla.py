"""Frontier-based single-source shortest paths using spla sparse primitives."""

import math

from pyspla import FLOAT, Scalar, Vector

INF = math.inf


def make_vector(n):
    """Vector of length n filled with INF (the 'unreached' sentinel)."""
    v = Vector(n, FLOAT)
    v.set_fill_value(Scalar(FLOAT, INF))
    return v


def sssp_spla(start, A, push_only=False, pull_only=False, push_pull=True, front_factor=0.05):
    """Single-source shortest paths via frontier (dynamic Bellman-Ford) relaxation.

    Each iteration relaxes the edges incident to the current frontier of
    improved vertices using either a vector-matrix product (push, vxm) or a
    matrix-vector product (pull, mxv); in push_pull mode the cheaper one is
    picked by comparing the frontier density against front_factor. The loop
    stops when an iteration improves no distance.

    Args:
        start: source vertex.
        A: weighted adjacency matrix, A[i, j] is the weight of the edge i -> j.
        push_only: always use push (vxm) propagation.
        pull_only: always use pull (mxv) propagation.
        push_pull: pick push or pull per iteration by frontier density.
        front_factor: density threshold at or below which push is preferred.

    Returns:
        dist, where dist[v] is the shortest path weight from start to v
        (INF if v is unreachable).
    """
    n = A.n_rows
    if not (push_only or pull_only or push_pull):
        push_only = True

    mask = Vector(n, FLOAT)
    init_inf = Scalar(FLOAT, INF)
    dist = make_vector(n)
    dist.set(start, 0.0)
    feedback = make_vector(n)
    feedback.set(start, 0.0)
    frontier = make_vector(n)
    fs = feedback.count_mf().get()

    while fs > 0:
        front_density = fs / n
        is_push_better = front_density <= front_factor

        if push_only or (push_pull and is_push_better):
            feedback.vxm(
                mask,
                A,
                op_mult=FLOAT.PLUS,
                op_add=FLOAT.MIN,
                op_select=FLOAT.ALWAYS,
                init=init_inf,
                out=frontier,
            )
        else:
            A.mxv(
                mask,
                feedback,
                op_mult=FLOAT.PLUS,
                op_add=FLOAT.MIN,
                op_select=FLOAT.ALWAYS,
                init=init_inf,
                out=frontier,
            )

        dist.eadd_fdb(frontier, FLOAT.MIN, feedback)
        fs = feedback.count_mf().get()

    return dist
