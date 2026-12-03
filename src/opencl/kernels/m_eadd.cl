/**********************************************************************************/
/* This file is part of spla project                                              */
/* https://github.com/SparseLinearAlgebra/spla                                    */
/**********************************************************************************/
/* MIT License                                                                    */
/*                                                                                */
/* Copyright (c) 2023 SparseLinearAlgebra                                         */
/*                                                                                */
/* Permission is hereby granted, free of charge, to any person obtaining a copy   */
/* of this software and associated documentation files (the "Software"), to deal  */
/* in the Software without restriction, including without limitation the rights   */
/* to use, copy, modify, merge, publish, distribute, sublicense, and/or sell      */
/* copies of the Software, and to permit persons to whom the Software is          */
/* furnished to do so, subject to the following conditions:                       */
/*                                                                                */
/* The above copyright notice and this permission notice shall be included in all */
/* copies or substantial portions of the Software.                                */
/*                                                                                */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR     */
/* IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,       */
/* FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE    */
/* AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER         */
/* LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,  */
/* OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE  */
/* SOFTWARE.                                                                      */
/**********************************************************************************/

#include "common_def.cl"
#include "common_func.cl"

__kernel void m_eadd_count(
        __global const uint* a_ap,
        __global const uint* a_aj,
        __global const TYPE* a_ax,
        __global const uint* b_ap,
        __global const uint* b_aj,
        __global const TYPE* b_ax,
        __global uint*       row_counts,
        const uint           n_rows,
        const TYPE           fill) {

    const uint r = get_global_id(0);
    if (r >= n_rows) return;

    if (r == 0) {
        row_counts[n_rows] = 0;
    }

    uint ia    = a_ap[r];
    uint ea    = a_ap[r + 1];
    uint ib    = b_ap[r];
    uint eb    = b_ap[r + 1];
    uint count = 0;

    while (ia < ea && ib < eb) {
        const uint ca = a_aj[ia];
        const uint cb = b_aj[ib];

        TYPE v;

        if (ca < cb) {
            v = a_ax[ia];
            ++ia;
        } else if (cb < ca) {
            v = b_ax[ib];
            ++ib;
        } else {
            v = OP_BINARY(a_ax[ia], b_ax[ib]);
            ++ia;
            ++ib;
        }

        if (v != fill) {
            ++count;
        }
    }

    while (ia < ea) {
        if (a_ax[ia] != fill) {
            ++count;
        }
        ++ia;
    }
    while (ib < eb) {
        if (b_ax[ib] != fill) {
            ++count;
        }
        ++ib;
    }

    row_counts[r] = count;
}

__kernel void m_eadd_scatter(
        __global const uint* a_ap,
        __global const uint* a_aj,
        __global const TYPE* a_ax,
        __global const uint* b_ap,
        __global const uint* b_aj,
        __global const TYPE* b_ax,
        __global const uint* row_offsets,
        __global uint*       r_aj,
        __global TYPE*       r_ax,
        const uint           n_rows,
        const TYPE           fill) {

    const uint r = get_global_id(0);
    if (r >= n_rows) return;

    uint ia = a_ap[r];
    uint ea = a_ap[r + 1];
    uint ib = b_ap[r];
    uint eb = b_ap[r + 1];
    uint k  = row_offsets[r];

    while (ia < ea && ib < eb) {
        const uint ca = a_aj[ia];
        const uint cb = b_aj[ib];

        uint col;
        TYPE v;

        if (ca < cb) {
            col = ca;
            v   = a_ax[ia];
            ++ia;
        } else if (cb < ca) {
            col = cb;
            v   = b_ax[ib];
            ++ib;
        } else {
            col = ca;
            v   = OP_BINARY(a_ax[ia], b_ax[ib]);
            ++ia;
            ++ib;
        }

        if (v != fill) {
            r_aj[k] = col;
            r_ax[k] = v;
            ++k;
        }
    }

    while (ia < ea) {
        if (a_ax[ia] != fill) {
            r_aj[k] = a_aj[ia];
            r_ax[k] = a_ax[ia];
            ++k;
        }
        ++ia;
    }
    while (ib < eb) {
        if (b_ax[ib] != fill) {
            r_aj[k] = b_aj[ib];
            r_ax[k] = b_ax[ib];
            ++k;
        }
        ++ib;
    }
}

__kernel void m_eadd_count_group(
        __global const uint* a_ap,
        __global const uint* a_aj,
        __global const TYPE* a_ax,
        __global const uint* b_ap,
        __global const uint* b_aj,
        __global const TYPE* b_ax,
        __global uint*       row_counts,
        const uint           n_rows,
        const TYPE           fill) {

    __local uint local_counts[GROUP_SIZE];

    const uint r   = get_group_id(0);
    const uint lid = get_local_id(0);

    if (r == 0 && lid == 0) {
        row_counts[n_rows] = 0;
    }

    const uint a_start = a_ap[r];
    const uint a_end   = a_ap[r + 1];
    const uint b_start = b_ap[r];
    const uint b_end   = b_ap[r + 1];

    const uint a_len = a_end - a_start;
    const uint chunk = (a_len + GROUP_SIZE - 1) / GROUP_SIZE;

    const uint a0 = a_start + min(lid * chunk, a_len);
    const uint a1 = a_start + min((lid + 1) * chunk, a_len);

    uint b0;
    uint b1;

    if (lid == 0) {
        b0 = b_start;
    } else if (a0 == a_end) {
        b0 = b_end;
    } else {
        b0 = b_start + lower_bound(a_aj[a0], 0, b_end - b_start, b_aj + b_start);
    }

    if (lid == GROUP_SIZE - 1 || a1 == a_end) {
        b1 = b_end;
    } else {
        b1 = b_start + lower_bound(a_aj[a1], 0, b_end - b_start, b_aj + b_start);
    }

    uint i     = a0;
    uint j     = b0;
    uint count = 0;

    while (i < a1 && j < b1) {
        const uint ca = a_aj[i];
        const uint cb = b_aj[j];

        TYPE v;

        if (ca < cb) {
            v = a_ax[i];
            ++i;
        } else if (cb < ca) {
            v = b_ax[j];
            ++j;
        } else {
            v = OP_BINARY(a_ax[i], b_ax[j]);
            ++i;
            ++j;
        }

        if (v != fill) {
            ++count;
        }
    }

    while (i < a1) {
        if (a_ax[i] != fill) {
            ++count;
        }
        ++i;
    }
    while (j < b1) {
        if (b_ax[j] != fill) {
            ++count;
        }
        ++j;
    }

    local_counts[lid] = count;
    barrier(CLK_LOCAL_MEM_FENCE);

    if (lid == 0) {
        uint total = 0;
        for (uint t = 0; t < GROUP_SIZE; ++t) {
            total += local_counts[t];
        }
        row_counts[r] = total;
    }
}

__kernel void m_eadd_scatter_group(
        __global const uint* a_ap,
        __global const uint* a_aj,
        __global const TYPE* a_ax,
        __global const uint* b_ap,
        __global const uint* b_aj,
        __global const TYPE* b_ax,
        __global const uint* row_offsets,
        __global uint*       r_aj,
        __global TYPE*       r_ax,
        const uint           n_rows,
        const TYPE           fill) {

    __local uint local_counts[GROUP_SIZE];

    const uint r   = get_group_id(0);
    const uint lid = get_local_id(0);

    const uint a_start = a_ap[r];
    const uint a_end   = a_ap[r + 1];
    const uint b_start = b_ap[r];
    const uint b_end   = b_ap[r + 1];

    const uint a_len = a_end - a_start;
    const uint chunk = (a_len + GROUP_SIZE - 1) / GROUP_SIZE;

    const uint a0 = a_start + min(lid * chunk, a_len);
    const uint a1 = a_start + min((lid + 1) * chunk, a_len);

    uint b0;
    uint b1;

    if (lid == 0) {
        b0 = b_start;
    } else if (a0 == a_end) {
        b0 = b_end;
    } else {
        b0 = b_start + lower_bound(a_aj[a0], 0, b_end - b_start, b_aj + b_start);
    }

    if (lid == GROUP_SIZE - 1 || a1 == a_end) {
        b1 = b_end;
    } else {
        b1 = b_start + lower_bound(a_aj[a1], 0, b_end - b_start, b_aj + b_start);
    }

    uint i     = a0;
    uint j     = b0;
    uint count = 0;

    while (i < a1 && j < b1) {
        const uint ca = a_aj[i];
        const uint cb = b_aj[j];

        TYPE v;

        if (ca < cb) {
            v = a_ax[i];
            ++i;
        } else if (cb < ca) {
            v = b_ax[j];
            ++j;
        } else {
            v = OP_BINARY(a_ax[i], b_ax[j]);
            ++i;
            ++j;
        }

        if (v != fill) {
            ++count;
        }
    }

    while (i < a1) {
        if (a_ax[i] != fill) {
            ++count;
        }
        ++i;
    }
    while (j < b1) {
        if (b_ax[j] != fill) {
            ++count;
        }
        ++j;
    }

    local_counts[lid] = count;
    barrier(CLK_LOCAL_MEM_FENCE);

    if (lid == 0) {
        uint acc = 0;
        for (uint t = 0; t < GROUP_SIZE; ++t) {
            const uint c    = local_counts[t];
            local_counts[t] = acc;
            acc += c;
        }
    }

    barrier(CLK_LOCAL_MEM_FENCE);

    uint k = row_offsets[r] + local_counts[lid];

    i = a0;
    j = b0;

    while (i < a1 && j < b1) {
        const uint ca = a_aj[i];
        const uint cb = b_aj[j];

        uint col;
        TYPE v;

        if (ca < cb) {
            col = ca;
            v   = a_ax[i];
            ++i;
        } else if (cb < ca) {
            col = cb;
            v   = b_ax[j];
            ++j;
        } else {
            col = ca;
            v   = OP_BINARY(a_ax[i], b_ax[j]);
            ++i;
            ++j;
        }

        if (v != fill) {
            r_aj[k] = col;
            r_ax[k] = v;
            ++k;
        }
    }

    while (i < a1) {
        if (a_ax[i] != fill) {
            r_aj[k] = a_aj[i];
            r_ax[k] = a_ax[i];
            ++k;
        }
        ++i;
    }
    while (j < b1) {
        if (b_ax[j] != fill) {
            r_aj[k] = b_aj[j];
            r_ax[k] = b_ax[j];
            ++k;
        }
        ++j;
    }
}
