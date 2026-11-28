"""Classic (reference) triangle counting on plain Python adjacency structures."""


def tc_naive(graph, n):
    """Count triangles by enumerating all length-2 walks.

    Args:
        graph: adjacency list of an undirected graph (both directions present).
        n: number of vertices.

    Returns:
        The number of triangles (each 3-cycle is counted once).
    """
    triangles = 0

    for i in range(n):
        for j in graph[i]:
            for k in graph[j]:
                if k in graph[i]:
                    triangles += 1

    return triangles // 6
