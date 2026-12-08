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

#include "test_common.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <random>
#include <thread>
#include <vector>

#include <spla.hpp>

namespace {

    const float kInf = std::numeric_limits<float>::max();

    // A single directed edge with a positive weight.
    struct Edge {
        spla::uint i;
        spla::uint j;
        float      w;
    };

    // Build a spla::Matrix and the naive adjacency lists from the same edge list.
    void build_graph(const std::vector<Edge>&              edges,
                     spla::uint                            N,
                     spla::ref_ptr<spla::Matrix>&          A,
                     std::vector<std::vector<spla::uint>>& Ai,
                     std::vector<std::vector<float>>&      Ax) {
        A = spla::Matrix::make(N, N, spla::FLOAT);
        Ai.assign(N, std::vector<spla::uint>());
        Ax.assign(N, std::vector<float>());

        for (const auto& e : edges) {
            A->set_float(e.i, e.j, e.w);
            Ai[e.i].push_back(e.j);
            Ax[e.i].push_back(e.w);
        }
    }

    // Run sssp on the accelerator. If it does not terminate within the timeout the
    // process is aborted: a non-terminating sssp is the historical bug under test,
    // and the still-running worker thread cannot be safely joined, so letting it
    // keep the accelerator busy would corrupt the remaining tests.
    void run_sssp_timed(spla::ref_ptr<spla::Vector>     v,
                        spla::ref_ptr<spla::Matrix>     A,
                        spla::uint                      s,
                        spla::ref_ptr<spla::Descriptor> desc,
                        int                             timeout_ms) {
        std::atomic<bool> done{false};
        std::thread       worker([&]() {
            spla::sssp(v, A, s, desc);
            done.store(true);
        });

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
        while (!done.load()) {
            if (std::chrono::steady_clock::now() > deadline) {
                std::cerr << "FATAL: sssp did not terminate within " << timeout_ms
                          << " ms (non-termination bug on directed graph)" << std::endl;
                std::_Exit(1);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }

        worker.join();
    }

    // Assert that the accelerator distances match the naive reference.
    void expect_distances(const spla::ref_ptr<spla::Vector>& v,
                          const std::vector<float>&          ref,
                          float                              tol = 1e-4f) {
        ASSERT_EQ(v->get_n_rows(), ref.size());
        for (spla::uint i = 0; i < ref.size(); ++i) {
            float val = 0.0f;
            v->get_float(i, val);

            if (ref[i] >= kInf / 2) {
                EXPECT_GE(val, kInf / 2) << "vertex " << i << " should be unreachable";
            } else {
                EXPECT_LT(val, kInf / 2) << "vertex " << i << " should be reachable";
                EXPECT_NEAR(val, ref[i], tol) << "vertex " << i;
            }
        }
    }

    // Run one directed-graph scenario and check it against the naive reference.
    void check_case(const std::string&              name,
                    const std::vector<Edge>&        edges,
                    spla::uint                      N,
                    spla::uint                      s,
                    spla::ref_ptr<spla::Descriptor> desc) {
        spla::ref_ptr<spla::Matrix>          A;
        std::vector<std::vector<spla::uint>> Ai;
        std::vector<std::vector<float>>      Ax;
        build_graph(edges, N, A, Ai, Ax);

        std::vector<float> ref(N);
        spla::sssp_naive(ref, Ai, Ax, s, spla::ref_ptr<spla::Descriptor>());

        auto v = spla::Vector::make(N, spla::FLOAT);
        run_sssp_timed(v, A, s, desc, 30000);

        expect_distances(v, ref);
    }

}// namespace

TEST(sssp_directed, path) {
    // 0 -> 1 -> 2 -> ... -> 99 (unit weights). The sink has no out-edges, which
    // historically left a stale feedback and made the loop never terminate.
    std::vector<Edge> edges;
    for (spla::uint i = 0; i < 99; ++i) edges.push_back({i, i + 1, 1.0f});

    check_case("path", edges, 100, 0, spla::Descriptor::make());
}

TEST(sssp_directed, fork) {
    // 0 -> 1 -> 2 and 0 -> 3 -> 4. The frontier becomes dense enough to switch to
    // the pull phase, which historically aggregated over out-neighbors and produced
    // a premature empty frontier (wrong distances).
    std::vector<Edge> edges = {{0, 1, 1.0f}, {1, 2, 1.0f}, {0, 3, 1.0f}, {3, 4, 1.0f}};

    check_case("fork", edges, 5, 0, spla::Descriptor::make());
}

TEST(sssp_directed, fork_pull_only) {
    // Force the pull phase to isolate the mxv (in-neighbor aggregation) path.
    std::vector<Edge> edges = {{0, 1, 1.0f}, {1, 2, 1.0f}, {0, 3, 1.0f}, {3, 4, 1.0f}};

    auto desc = spla::Descriptor::make();
    desc->set_traversal_mode(spla::Descriptor::TraversalMode::Pull);
    check_case("fork_pull_only", edges, 5, 0, desc);
}

TEST(sssp_directed, fork_push_only) {
    // Force the push phase to isolate the vxm / feedback-counting path.
    std::vector<Edge> edges = {{0, 1, 1.0f}, {1, 2, 1.0f}, {0, 3, 1.0f}, {3, 4, 1.0f}};

    auto desc = spla::Descriptor::make();
    desc->set_traversal_mode(spla::Descriptor::TraversalMode::Push);
    check_case("fork_push_only", edges, 5, 0, desc);
}

TEST(sssp_directed, cycle) {
    // 0 -> 1 -> ... -> 99 -> 0 (unit weights). Every vertex has an out-edge.
    std::vector<Edge> edges;
    for (spla::uint i = 0; i < 99; ++i) edges.push_back({i, i + 1, 1.0f});
    edges.push_back({99, 0, 1.0f});

    check_case("cycle", edges, 100, 0, spla::Descriptor::make());
}

TEST(sssp_directed, random_directed) {
    // A small random directed graph with positive integer weights and a few
    // unreachable vertices, exercised with the default push-pull schedule.
    const spla::uint                          N = 64;
    std::mt19937                              rng(12345);
    std::uniform_int_distribution<spla::uint> dst(0, N - 1);
    std::uniform_int_distribution<int>        weight(1, 10);

    std::vector<Edge>              edges;
    std::vector<std::vector<bool>> present(N, std::vector<bool>(N, false));
    for (int k = 0; k < 200; ++k) {
        const spla::uint i = dst(rng);
        const spla::uint j = dst(rng);
        if (i == j || present[i][j]) continue;
        present[i][j] = true;
        edges.push_back({i, j, float(weight(rng))});
    }

    check_case("random_directed", edges, N, 0, spla::Descriptor::make());
}

int main(int argc, char* argv[]) {
    ::testing::GTEST_FLAG(catch_exceptions) = false;
    ::testing::InitGoogleTest(&argc, argv);

    const char* env_platform = std::getenv("SPLA_OPENCL_PLATFORM");
    const int   platform     = env_platform ? std::atoi(env_platform) : 0;
    const char* env_device   = std::getenv("SPLA_OPENCL_DEVICE");
    const int   device       = env_device ? std::atoi(env_device) : 0;

    spla::Library::get()->set_platform(platform);
    spla::Library::get()->set_device(device);
    spla::Library::get()->set_queues_count(1);
    spla::Library::get()->set_force_no_acceleration(false);

    int ret = RUN_ALL_TESTS();

    spla::Library::get()->finalize();
    return ret;
}
