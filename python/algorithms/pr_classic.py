"""Classic (reference) PageRank on plain Python adjacency structures."""

import math


def pagerank_naive(Ai, Ax, alpha, eps):
    """PageRank by power iteration.

    Repeats p[i] = (1 - alpha) / N + sum_k Ax[i][k] * p[Ai[i][k]] until the
    L2 norm of the change drops below eps.

    Args:
        Ai: Ai[i] is the list of vertices contributing to i.
        Ax: Ax[i][k] is the weight of the contribution of Ai[i][k] to i.
        alpha: damping factor.
        eps: convergence tolerance (L2 norm of the rank change).

    Returns:
        The converged PageRank vector.
    """
    N = len(Ai)
    p_prev = [1.0 / N] * N
    error = eps + 1.0
    while error > eps:
        p = [0.0] * N
        for i in range(N):
            s = 0.0
            for k in range(len(Ai[i])):
                s += Ax[i][k] * p_prev[Ai[i][k]]
            p[i] = s + (1.0 - alpha) / N
        error = 0.0
        for i in range(N):
            diff = p[i] - p_prev[i]
            error += diff * diff
        error = math.sqrt(error)
        p_prev, p = p, p_prev

    return p_prev
