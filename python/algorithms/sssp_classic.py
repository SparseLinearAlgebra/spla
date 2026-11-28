"""Classic (reference) single-source shortest paths on plain Python structures."""

import math

INF = math.inf


def sssp_naive(start, graph, n):
    """Single-source shortest paths by Bellman-Ford.

    Args:
        start: source vertex.
        graph: adjacency list of (neighbor, weight) pairs.
        n: number of vertices.

    Returns:
        dist, where dist[v] is the shortest path weight from start to v
        (INF if v is unreachable).
    """
    dist = [INF] * n
    dist[start] = 0

    for _ in range(n - 1):
        for u in range(n):
            if dist[u] != INF:
                for v, w in graph[u]:
                    dist[v] = min(dist[v], dist[u] + w)

    return dist
