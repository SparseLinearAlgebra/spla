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

#include <spla.hpp>

#include <filesystem>
#include <fstream>
#include <string>

namespace {

    // Write the given MTX content to a temporary file and return its path.
    std::filesystem::path write_temp_mtx(const std::string& name, const std::string& content) {
        auto          path = std::filesystem::temp_directory_path() / name;
        std::ofstream out(path);
        out << content;
        out.close();
        return path;
    }

}// namespace

// A 3x3 matrix with an edge referencing vertex 5 (out of range, n_cols = 3).
// MtxLoader::load must reject it (return false) instead of accepting the
// out-of-range index and causing out-of-bounds access downstream.
TEST(mtx_loader_oob, rejects_out_of_range_index) {
    const std::string content =
            "%%MatrixMarket matrix coordinate directed real\n"
            "3 3 2\n"
            "1 2 1.0\n"
            "1 5 1.0\n";

    auto path = write_temp_mtx("spla_test_mtx_oob.mtx", content);

    spla::MtxLoader loader;
    // Must return false and must not crash / abort.
    EXPECT_FALSE(loader.load(path));

    std::filesystem::remove(path);
}

// A 3x3 matrix with a zero row index. MTX files declare 1-based indices,
// but zero-based indexing is a common programmer mistake; the loader must
// reject it instead of silently shifting the edge.
TEST(mtx_loader_oob, rejects_zero_row_index) {
    const std::string content =
            "%%MatrixMarket matrix coordinate directed real\n"
            "3 3 2\n"
            "1 2 1.0\n"
            "0 2 1.0\n";

    auto path = write_temp_mtx("spla_test_mtx_zero_row.mtx", content);

    spla::MtxLoader loader;
    // Must return false and must not crash / abort.
    EXPECT_FALSE(loader.load(path));

    std::filesystem::remove(path);
}

// Same for a zero column index.
TEST(mtx_loader_oob, rejects_zero_col_index) {
    const std::string content =
            "%%MatrixMarket matrix coordinate directed real\n"
            "3 3 2\n"
            "1 2 1.0\n"
            "2 0 1.0\n";

    auto path = write_temp_mtx("spla_test_mtx_zero_col.mtx", content);

    spla::MtxLoader loader;
    // Must return false and must not crash / abort.
    EXPECT_FALSE(loader.load(path));

    std::filesystem::remove(path);
}

// A well-formed 3x3 matrix with all indices in range must still load
// successfully (return true).
TEST(mtx_loader_oob, accepts_valid_matrix) {
    const std::string content =
            "%%MatrixMarket matrix coordinate directed real\n"
            "3 3 2\n"
            "1 2 1.0\n"
            "2 3 2.0\n";

    auto path = write_temp_mtx("spla_test_mtx_valid.mtx", content);

    spla::MtxLoader loader;
    EXPECT_TRUE(loader.load(path));
    EXPECT_EQ(loader.get_n_rows(), 3u);
    EXPECT_EQ(loader.get_n_cols(), 3u);

    std::filesystem::remove(path);
}

SPLA_GTEST_MAIN
