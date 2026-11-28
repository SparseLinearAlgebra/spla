"""Classic (reference) graph algorithms on plain Python adjacency structures.

Used as a correctness baseline for the spla implementations.
"""

from collections import deque


def bfs_naive(start, graph, n):
    """Breadth-first search from `start` over an adjacency list.

    Args:
        start: source vertex.
        graph: adjacency list, graph[u] is the list of neighbors of u.
        n: number of vertices.

    Returns:
        depth, where depth[v] is the shortest path length (in edges) from
        start to v, or None if v is unreachable.
    """
    depth = [None] * n
    q = deque()
    depth[start] = 0
    q.append(start)

    while q:
        u = q.popleft()
        for v in graph[u]:
            if depth[v] is None:
                depth[v] = depth[u] + 1
                q.append(v)

    return depth
