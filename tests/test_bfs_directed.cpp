/**********************************************************************************/
/* This file is part of spla project                                              */
/* https://github.com/SparseLinearAlgebra/spla                                    */
/**********************************************************************************/
/* MIT License                                                                    */
/*                                                                                */
/* Copyright (c) 2023 SparseLinearAlgebra                                         */
/*                                                                                */
/* Permission is hereby granted, free of charge, to any person obtaining a copy   */
/* of this software and associated documentation files (the "Software"), to deal */
/* in the Software without restriction, including without limitation the rights  */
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

#include "test_common.hpp"

#include <algorithm>
#include <cstdlib>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include <spla.hpp>

namespace {

    bool g_acc_ready = false;

    // Build a spla::Matrix from a list of directed edges (i -> j) and the
    // matching adjacency lists for the naive reference implementation.
    void build_graph(uint                                      n,
                     const std::vector<std::pair<uint, uint>>& edges,
                     spla::ref_ptr<spla::Matrix>&              A,
                     std::vector<std::vector<spla::uint>>&     ref_A) {
        A = spla::Matrix::make(n, n, spla::INT);
        ref_A.assign(n, std::vector<spla::uint>());

        for (const auto& e : edges) {
            A->set_int(e.first, e.second, 1);
            ref_A[e.first].push_back(e.second);
        }
    }

    // Run spla::bfs on the accelerator and check the depths against bfs_naive.
    void expect_bfs_matches_naive(const char*                               name,
                                  uint                                      n,
                                  const std::vector<std::pair<uint, uint>>& edges,
                                  uint                                      s,
                                  spla::Descriptor::TraversalMode           mode,
                                  float                                     front_factor) {
        spla::ref_ptr<spla::Matrix>          A;
        std::vector<std::vector<spla::uint>> ref_A;
        build_graph(n, edges, A, ref_A);

        spla::ref_ptr<spla::Descriptor> desc = spla::Descriptor::make();
        desc->set_traversal_mode(mode);
        desc->set_front_factor(front_factor);

        spla::ref_ptr<spla::Vector> v = spla::Vector::make(n, spla::INT);
        ASSERT_EQ(spla::bfs(v, A, s, desc), spla::Status::Ok);

        std::vector<int> ref_v(n);
        ASSERT_EQ(spla::bfs_naive(ref_v, ref_A, s, spla::ref_ptr<spla::Descriptor>()), spla::Status::Ok);

        for (uint i = 0; i < n; i++) {
            int actual = -1;
            ASSERT_EQ(v->get_int(i, actual), spla::Status::Ok);
            EXPECT_EQ(actual, ref_v[i]) << name << " mode=" << static_cast<int>(mode) << " vertex " << i;
        }
    }

    // Run all three traversal modes over the given directed graph.
    void expect_bfs_all_modes(const char*                               name,
                              uint                                      n,
                              const std::vector<std::pair<uint, uint>>& edges,
                              uint                                      s) {
        expect_bfs_matches_naive(name, n, edges, s, spla::Descriptor::TraversalMode::Push, 0.5f);
        expect_bfs_matches_naive(name, n, edges, s, spla::Descriptor::TraversalMode::Pull, 0.5f);
        expect_bfs_matches_naive(name, n, edges, s, spla::Descriptor::TraversalMode::PushPull, 0.5f);
    }

    // Directed path 0 -> 1 -> 2 -> ... -> (n-1).
    std::vector<std::pair<uint, uint>> make_path(uint n) {
        std::vector<std::pair<uint, uint>> edges;
        for (uint i = 0; i + 1 < n; i++) {
            edges.emplace_back(i, i + 1);
        }
        return edges;
    }

    // Directed ladder: two rails (top 0..L-1, bottom L..2L-1) with rungs,
    // every edge directed forward / downward.
    std::vector<std::pair<uint, uint>> make_ladder(uint L) {
        std::vector<std::pair<uint, uint>> edges;
        for (uint c = 0; c + 1 < L; c++) {
            edges.emplace_back(c, c + 1);        // top rail
            edges.emplace_back(L + c, L + c + 1);// bottom rail
        }
        for (uint c = 0; c < L; c++) {
            edges.emplace_back(c, L + c);// rung
        }
        return edges;
    }

    // Small random directed graph: each unordered pair kept in one random
    // direction. Returns false if the result happens to be symmetric.
    bool make_random_directed(uint n, uint n_edges, uint seed, std::vector<std::pair<uint, uint>>& edges) {
        std::mt19937                    rng(seed);
        std::set<std::pair<uint, uint>> seen;

        while (edges.size() < n_edges) {
            uint i = rng() % n;
            uint j = rng() % n;
            if (i == j) continue;

            auto key = std::minmax(i, j);
            if (!seen.insert(key).second) continue;

            if (rng() % 2 == 0)
                edges.emplace_back(i, j);
            else
                edges.emplace_back(j, i);
        }

        // The test only makes sense on a genuinely asymmetric graph.
        std::set<std::pair<uint, uint>> adj(edges.begin(), edges.end());
        for (const auto& e : edges) {
            if (!adj.count({e.second, e.first})) return true;
        }
        return false;
    }

}// namespace

TEST(bfs_directed, path) {
    if (!g_acc_ready) GTEST_SKIP() << "no OpenCL accelerator available";

    const uint n = 16;
    expect_bfs_all_modes("path", n, make_path(n), 0);
}

TEST(bfs_directed, path_middle_source) {
    if (!g_acc_ready) GTEST_SKIP() << "no OpenCL accelerator available";

    const uint n = 16;
    // Source in the middle: only the suffix is reachable.
    expect_bfs_all_modes("path-middle", n, make_path(n), n / 2);
}

TEST(bfs_directed, ladder) {
    if (!g_acc_ready) GTEST_SKIP() << "no OpenCL accelerator available";

    const uint L = 12;
    expect_bfs_all_modes("ladder", 2 * L, make_ladder(L), 0);
}

TEST(bfs_directed, random) {
    if (!g_acc_ready) GTEST_SKIP() << "no OpenCL accelerator available";

    const uint n       = 64;
    const uint n_edges = 200;

    for (uint seed : {1u, 7u, 42u}) {
        std::vector<std::pair<uint, uint>> edges;
        ASSERT_TRUE(make_random_directed(n, n_edges, seed, edges)) << "generated graph is symmetric, test would be vacuous";
        expect_bfs_all_modes("random", n, edges, 0);
    }
}

TEST(bfs_directed, symmetric_regression) {
    if (!g_acc_ready) GTEST_SKIP() << "no OpenCL accelerator available";

    // Undirected (symmetric) graph: both directions of every edge present.
    // Must keep working after the directed fix (A^T == A there).
    const uint                         L     = 12;
    std::vector<std::pair<uint, uint>> edges = make_ladder(L);
    for (const auto& e : edges) {
        edges.emplace_back(e.second, e.first);
    }

    expect_bfs_all_modes("symmetric-ladder", 2 * L, edges, 0);
}

int main(int argc, char* argv[]) {
    ::testing::GTEST_FLAG(catch_exceptions) = false;
    ::testing::InitGoogleTest(&argc, argv);

    auto* lib = spla::Library::get();

    const char* p_env    = std::getenv("SPLA_OPENCL_PLATFORM");
    const char* d_env    = std::getenv("SPLA_OPENCL_DEVICE");
    const int   platform = p_env ? std::atoi(p_env) : 0;
    const int   device   = d_env ? std::atoi(d_env) : 0;

    if (lib->set_platform(platform) == spla::Status::Ok && lib->set_device(device) == spla::Status::Ok) {
        lib->set_queues_count(1);
        lib->set_force_no_acceleration(false);

        std::string info;
        g_acc_ready = (lib->get_accelerator_info(info) == spla::Status::Ok);
    }

    if (!g_acc_ready) {
        lib->set_force_no_acceleration(true);
    }

    int ret = RUN_ALL_TESTS();
    lib->finalize();
    return ret;
}
