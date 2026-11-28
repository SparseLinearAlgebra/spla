#include "test_common.hpp"

#include <spla.hpp>

#include <climits>
#include <vector>

using uint = spla::uint;

static bool ensure_opencl() {
    auto* lib = spla::Library::get();
    if (lib->get_accelerator() != nullptr) {
        return true;
    }
    return lib->set_accelerator(spla::AcceleratorType::OpenCL) == spla::Status::Ok &&
           lib->get_accelerator() != nullptr;
}

static void put(spla::ref_ptr<spla::Matrix>& m, uint i, uint j, int v) {
    m->set_int(i, j, v);
}

static uint nnz(spla::ref_ptr<spla::Matrix>& m) {
    spla::ref_ptr<spla::MemView> k1;
    spla::ref_ptr<spla::MemView> k2;
    spla::ref_ptr<spla::MemView> v;
    m->read(k1, k2, v);
    return static_cast<uint>(v->get_size() / sizeof(int));
}

TEST(opencl_matrix, eadd_int) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 4, N = 5;
    auto       A = spla::Matrix::make(M, N, spla::INT);
    auto       B = spla::Matrix::make(M, N, spla::INT);
    auto       R = spla::Matrix::make(M, N, spla::INT);

    put(A, 0, 0, 1);
    put(A, 0, 2, 3);
    put(A, 1, 1, 5);
    put(A, 2, 4, 7);

    put(B, 0, 2, 10);
    put(B, 0, 3, 2);
    put(B, 1, 1, 4);
    put(B, 3, 0, 6);

    ASSERT_EQ(spla::exec_m_eadd(R, A, B, spla::PLUS_INT), spla::Status::Ok);

    int v = 0;
    R->get_int(0, 0, v);
    EXPECT_EQ(v, 1);
    R->get_int(0, 2, v);
    EXPECT_EQ(v, 13);
    R->get_int(0, 3, v);
    EXPECT_EQ(v, 2);
    R->get_int(1, 1, v);
    EXPECT_EQ(v, 9);
    R->get_int(2, 4, v);
    EXPECT_EQ(v, 7);
    R->get_int(3, 0, v);
    EXPECT_EQ(v, 6);

    EXPECT_EQ(nnz(R), 6u);
}

TEST(opencl_matrix, emult_int) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 4, N = 5;
    auto       A = spla::Matrix::make(M, N, spla::INT);
    auto       B = spla::Matrix::make(M, N, spla::INT);
    auto       R = spla::Matrix::make(M, N, spla::INT);

    put(A, 0, 0, 1);
    put(A, 0, 2, 3);
    put(A, 1, 1, 5);
    put(A, 2, 4, 7);

    put(B, 0, 2, 10);
    put(B, 0, 3, 2);
    put(B, 1, 1, 4);
    put(B, 3, 0, 6);

    ASSERT_EQ(spla::exec_m_emult(R, A, B, spla::PLUS_INT), spla::Status::Ok);

    int v = 0;
    R->get_int(0, 2, v);
    EXPECT_EQ(v, 13);
    R->get_int(1, 1, v);
    EXPECT_EQ(v, 9);
    R->get_int(0, 0, v);
    EXPECT_EQ(v, 0);

    EXPECT_EQ(nnz(R), 2u);
}

TEST(opencl_matrix, eadd_fill_filter_int) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 4, N = 5;
    auto       A = spla::Matrix::make(M, N, spla::INT);
    auto       B = spla::Matrix::make(M, N, spla::INT);
    auto       R = spla::Matrix::make(M, N, spla::INT);

    R->set_fill_value(spla::Scalar::make_int(13));

    put(A, 0, 0, 1);
    put(A, 0, 2, 3);
    put(A, 1, 1, 5);
    put(A, 2, 4, 7);

    put(B, 0, 2, 10);
    put(B, 0, 3, 2);
    put(B, 1, 1, 4);
    put(B, 3, 0, 6);

    ASSERT_EQ(spla::exec_m_eadd(R, A, B, spla::PLUS_INT), spla::Status::Ok);

    int v = 0;
    R->get_int(0, 2, v);
    EXPECT_EQ(v, 13);

    EXPECT_EQ(nnz(R), 5u);
}

TEST(opencl_matrix, emult_disjoint_int) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 2, N = 2;
    auto       A = spla::Matrix::make(M, N, spla::INT);
    auto       B = spla::Matrix::make(M, N, spla::INT);
    auto       R = spla::Matrix::make(M, N, spla::INT);

    A->set_int(0, 0, 1);
    B->set_int(1, 1, 2);

    ASSERT_EQ(spla::exec_m_emult(R, A, B, spla::PLUS_INT), spla::Status::Ok);

    EXPECT_EQ(nnz(R), 0u);

    int v = 0;
    R->get_int(0, 0, v);
    EXPECT_EQ(v, 0);
}

TEST(opencl_matrix, emult_float) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 3, N = 3;
    auto       A = spla::Matrix::make(M, N, spla::FLOAT);
    auto       B = spla::Matrix::make(M, N, spla::FLOAT);
    auto       R = spla::Matrix::make(M, N, spla::FLOAT);

    A->set_float(0, 0, 2.0f);
    A->set_float(1, 2, 3.0f);
    B->set_float(0, 0, 4.0f);
    B->set_float(1, 1, 5.0f);

    ASSERT_EQ(spla::exec_m_emult(R, A, B, spla::PLUS_FLOAT), spla::Status::Ok);

    float v = 0;
    R->get_float(0, 0, v);
    EXPECT_FLOAT_EQ(v, 6.0f);

    EXPECT_EQ(nnz(R), 1u);
}

TEST(opencl_matrix, eadd_long_rows_int) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 4, N = 300;
    auto       A = spla::Matrix::make(M, N, spla::INT);
    auto       B = spla::Matrix::make(M, N, spla::INT);
    auto       R = spla::Matrix::make(M, N, spla::INT);

    for (uint r = 0; r < M; ++r) {
        for (uint c = 0; c < 100; ++c) {
            A->set_int(r, c, 1);
        }
        for (uint c = 50; c < 150; ++c) {
            B->set_int(r, c, 2);
        }
    }

    ASSERT_EQ(spla::exec_m_eadd(R, A, B, spla::PLUS_INT), spla::Status::Ok);

    int v = 0;
    R->get_int(0, 0, v);
    EXPECT_EQ(v, 1);
    R->get_int(0, 50, v);
    EXPECT_EQ(v, 3);
    R->get_int(0, 100, v);
    EXPECT_EQ(v, 2);
    R->get_int(3, 149, v);
    EXPECT_EQ(v, 2);

    EXPECT_EQ(nnz(R), 4u * 150u);
}

TEST(opencl_matrix, emult_long_rows_int) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 4, N = 300;
    auto       A = spla::Matrix::make(M, N, spla::INT);
    auto       B = spla::Matrix::make(M, N, spla::INT);
    auto       R = spla::Matrix::make(M, N, spla::INT);

    for (uint r = 0; r < M; ++r) {
        for (uint c = 0; c < 100; ++c) {
            A->set_int(r, c, 1);
        }
        for (uint c = 50; c < 150; ++c) {
            B->set_int(r, c, 2);
        }
    }

    ASSERT_EQ(spla::exec_m_emult(R, A, B, spla::PLUS_INT), spla::Status::Ok);

    int v = 0;
    R->get_int(0, 50, v);
    EXPECT_EQ(v, 3);
    R->get_int(0, 99, v);
    EXPECT_EQ(v, 3);
    R->get_int(0, 100, v);
    EXPECT_EQ(v, 0);

    EXPECT_EQ(nnz(R), 4u * 50u);
}

TEST(opencl_matrix, emult_long_rows_fill_int) {
    if (!ensure_opencl()) GTEST_SKIP() << "OpenCL accelerator is not available";

    const uint M = 4, N = 300;
    auto       A = spla::Matrix::make(M, N, spla::INT);
    auto       B = spla::Matrix::make(M, N, spla::INT);
    auto       R = spla::Matrix::make(M, N, spla::INT);

    R->set_fill_value(spla::Scalar::make_int(3));

    for (uint r = 0; r < M; ++r) {
        for (uint c = 0; c < 100; ++c) {
            A->set_int(r, c, 1);
        }
        for (uint c = 50; c < 150; ++c) {
            B->set_int(r, c, 2);
        }
    }

    ASSERT_EQ(spla::exec_m_emult(R, A, B, spla::PLUS_INT), spla::Status::Ok);

    int v = 0;
    R->get_int(0, 50, v);
    EXPECT_EQ(v, 3);

    EXPECT_EQ(nnz(R), 0u);
}

SPLA_GTEST_MAIN_WITH_FINALIZE
