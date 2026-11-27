from pyspla import INT, Matrix, Scalar


def _strict_lower(A: Matrix) -> Matrix:
    i, j, _ = A.to_lists()
    edges = sorted({(a, b) if a > b else (b, a) for a, b in zip(i, j) if a != b})
    li = [a for a, b in edges]
    lj = [b for a, b in edges]
    return Matrix.from_lists(li, lj, [1] * len(li), shape=A.shape, dtype=INT)


def tc_sandia(A: Matrix) -> int:
    L = _strict_lower(A)
    zero = Scalar(INT, 0)
    C = L.mxmT(
        L,
        L.transpose(),
        op_mult=INT.MULT,
        op_add=INT.PLUS,
        op_select=INT.GTZERO,
        init=zero,
    )
    return C.reduce(op_reduce=INT.PLUS, init=zero).get()


def tc_spla(A: Matrix) -> int:
    return tc_sandia(A)


def tc_spla_mxmT(A: Matrix) -> int:
    zero = Scalar(INT, 0)
    B = A.mxmT(A, A, op_mult=INT.MULT, op_add=INT.PLUS, op_select=INT.GTZERO, init=zero)
    return B.reduce(op_reduce=INT.PLUS, init=zero).get()
