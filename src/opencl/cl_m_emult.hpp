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

#ifndef SPLA_CL_M_EMULT_HPP
#define SPLA_CL_M_EMULT_HPP

#include <schedule/schedule_tasks.hpp>

#include <core/dispatcher.hpp>
#include <core/registry.hpp>
#include <core/tmatrix.hpp>
#include <core/top.hpp>
#include <core/tscalar.hpp>
#include <core/ttype.hpp>

#include <opencl/cl_accelerator.hpp>
#include <opencl/cl_alloc.hpp>
#include <opencl/cl_counter.hpp>
#include <opencl/cl_format_csr.hpp>
#include <opencl/cl_formats.hpp>
#include <opencl/cl_prefix_sum.hpp>
#include <opencl/cl_program_builder.hpp>
#include <opencl/generated/auto_m_emult.hpp>

namespace spla {

    static constexpr uint k_m_emult_group_size = 32;

    template<typename T>
    class Algo_m_emult_cl final : public RegistryAlgo {
    public:
        ~Algo_m_emult_cl() override = default;

        std::string get_name() override {
            return "m_emult";
        }

        std::string get_description() override {
            return "parallel element-wise mult matrix operation on opencl device";
        }

        Status execute(const DispatchContext& ctx) override {
            TIME_PROFILE_SCOPE("opencl/m_emult");

            auto t = ctx.task.template cast_safe<ScheduleTask_m_emult>();
            if (!t) {
                LOG_MSG(Status::InvalidArgument, "invalid task type for cl m_emult");
                return Status::InvalidArgument;
            }

            ref_ptr<TMatrix<T>>         R  = t->R.template cast_safe<TMatrix<T>>();
            ref_ptr<TMatrix<T>>         A  = t->A.template cast_safe<TMatrix<T>>();
            ref_ptr<TMatrix<T>>         B  = t->B.template cast_safe<TMatrix<T>>();
            ref_ptr<TOpBinary<T, T, T>> op = t->op.template cast_safe<TOpBinary<T, T, T>>();

            if (!R || !A || !B) {
                LOG_MSG(Status::InvalidArgument, "null matrix argument for cl m_emult");
                return Status::InvalidArgument;
            }
            if (!op) {
                LOG_MSG(Status::Error, "failed to cast binary operation");
                return Status::Error;
            }

            R->validate_wd(FormatMatrix::AccCsr);
            A->validate_rw(FormatMatrix::AccCsr);
            B->validate_rw(FormatMatrix::AccCsr);

            auto*       p_R = R->template get<CLCsr<T>>();
            const auto* p_A = A->template get<CLCsr<T>>();
            const auto* p_B = B->template get<CLCsr<T>>();

            const uint n_rows = R->get_n_rows();
            const T    fill   = R->get_fill_value();

            auto* p_cl_acc  = get_acc_cl();
            auto& queue     = p_cl_acc->get_queue_default();
            auto* tmp_alloc = p_cl_acc->get_alloc_tmp();

            std::shared_ptr<CLProgram> program;
            if (!ensure_kernel(op, program)) {
                return Status::CompilationError;
            }

            cl::Buffer cl_counts = tmp_alloc->alloc(sizeof(uint) * (n_rows + 1));

            const uint avg       = static_cast<uint>((p_A->values + p_B->values) / (2 * n_rows));
            const bool use_group = avg >= k_m_emult_group_size;

            const uint        wgs         = p_cl_acc->get_default_wgs();
            const uint        global_size = use_group ? n_rows * k_m_emult_group_size : align(n_rows, wgs);
            const uint        local_size  = use_group ? k_m_emult_group_size : wgs;
            const cl::NDRange global(global_size);
            const cl::NDRange local(local_size);

            auto kernel_count = program->make_kernel(use_group ? "m_emult_count_group" : "m_emult_count");
            kernel_count.setArg(0, p_A->Ap);
            kernel_count.setArg(1, p_A->Aj);
            kernel_count.setArg(2, p_A->Ax);
            kernel_count.setArg(3, p_B->Ap);
            kernel_count.setArg(4, p_B->Aj);
            kernel_count.setArg(5, p_B->Ax);
            kernel_count.setArg(6, cl_counts);
            kernel_count.setArg(7, n_rows);
            kernel_count.setArg(8, fill);
            queue.enqueueNDRangeKernel(kernel_count, cl::NDRange(), global, local);

            cl_exclusive_scan<uint>(queue, cl_counts, n_rows + 1,
                                    PLUS_UINT.template cast_safe<TOpBinary<uint, uint, uint>>(), tmp_alloc);

            CLCounterWrapper cl_total;
            queue.enqueueCopyBuffer(cl_counts, cl_total.buffer(), sizeof(uint) * n_rows, 0, sizeof(uint));
            const uint total = cl_total.get(queue);

            cl_csr_resize(n_rows, total == 0 ? 1 : total, *p_R);
            p_R->values = total;
            queue.enqueueCopyBuffer(cl_counts, p_R->Ap, 0, 0, sizeof(uint) * (n_rows + 1));

            auto kernel_scatter = program->make_kernel(use_group ? "m_emult_scatter_group" : "m_emult_scatter");
            kernel_scatter.setArg(0, p_A->Ap);
            kernel_scatter.setArg(1, p_A->Aj);
            kernel_scatter.setArg(2, p_A->Ax);
            kernel_scatter.setArg(3, p_B->Ap);
            kernel_scatter.setArg(4, p_B->Aj);
            kernel_scatter.setArg(5, p_B->Ax);
            kernel_scatter.setArg(6, p_R->Ap);
            kernel_scatter.setArg(7, p_R->Aj);
            kernel_scatter.setArg(8, p_R->Ax);
            kernel_scatter.setArg(9, n_rows);
            kernel_scatter.setArg(10, fill);
            queue.enqueueNDRangeKernel(kernel_scatter, cl::NDRange(), global, local);

            tmp_alloc->free_all();

            return Status::Ok;
        }

    private:
        bool ensure_kernel(const ref_ptr<TOpBinary<T, T, T>>& op, std::shared_ptr<CLProgram>& program) {
            CLProgramBuilder builder;
            builder.set_name("m_emult")
                    .add_type("TYPE", get_ttype<T>().template as<Type>())
                    .add_define("GROUP_SIZE", k_m_emult_group_size)
                    .add_op("OP_BINARY", op.template as<OpBinary>())
                    .set_source(source_m_emult)
                    .acquire();

            program = builder.get_program();
            return true;
        }
    };

}// namespace spla

#endif//SPLA_CL_M_EMULT_HPP
