// SPDX-License-Identifier: MIT
// Copyright (C) 2018-present iced project and contributors
// Adapted from iced-x86 code_asm/tests/mod.rs.
#include "test_utils.hpp"
#include <cstring>
#include "iced_x86/code_assembler.hpp"
#include "iced_x86/decoder.hpp"

namespace {
using namespace iced_x86;
using test::require;
using test::require_eq;
using Bytes = std::vector<uint8_t>;
ICED_TEST(assembler_prefixes) {
    CodeAssembler a(64);
    a.xacquire().lock().add(byte_ptr(rcx), dl);
    a.xrelease().lock().add(byte_ptr(rcx), dl);
    a.lock().add(byte_ptr(rcx), dl);
    a.rep().stosb();
    a.repe().cmpsb();
    a.repz().cmpsb();
    a.repne().cmpsb();
    a.repnz().cmpsb();
    a.bnd().call(rcx);
    a.notrack().call(rcx);
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0xF0, 0xF2, 0x00, 0x11, 0xF0, 0xF3, 0x00, 0x11, 0xF0, 0x00, 0x11, 0xF3, 0xAA, 0xF3,
                     0xA6, 0xF3, 0xA6, 0xF2, 0xA6, 0xF2, 0xA6, 0xF2, 0xFF, 0xD1, 0x3E, 0xFF, 0xD1},
               bytes, "test_prefixes");
}

ICED_TEST(assembler_prefixes_dup) {
    CodeAssembler a(64);
    a.xacquire().xacquire().lock().lock().add(byte_ptr(rcx), dl);
    a.xrelease().xrelease().lock().lock().add(byte_ptr(rcx), dl);
    a.lock().lock().add(byte_ptr(rcx), dl);
    a.rep().rep().stosb();
    a.repe().repe().cmpsb();
    a.repz().repz().cmpsb();
    a.repne().repne().cmpsb();
    a.repnz().repnz().cmpsb();
    a.bnd().bnd().call(rcx);
    a.notrack().notrack().call(rcx);
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0xF0, 0xF2, 0x00, 0x11, 0xF0, 0xF3, 0x00, 0x11, 0xF0, 0x00, 0x11, 0xF3, 0xAA, 0xF3,
                     0xA6, 0xF3, 0xA6, 0xF2, 0xA6, 0xF2, 0xA6, 0xF2, 0xFF, 0xD1, 0x3E, 0xFF, 0xD1},
               bytes, "test_prefixes_dup");
}

ICED_TEST(assembler_labels) {
    CodeAssembler a(64);
    (void)a.create_label();
    auto label1 = a.create_label();
    auto label2 = a.create_label();
    auto label3 = a.create_label();
    (void)a.create_label();

    a.set_label(label1);
    a.nop();
    a.set_label(label2);
    a.int3();
    a.je(label1);
    a.jb(label2);
    a.jo(label2);
    a.jne(label3);
    a.rdtsc();
    a.set_label(label3);
    a.nop();

    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x90, 0xCC, 0x74, 0xFC, 0x72, 0xFB, 0x70, 0xF9, 0x75, 0x02, 0x0F, 0x31, 0x90}, bytes,
               "test_labels");
}

ICED_TEST(assembler_anon_labels) {
    CodeAssembler a(64);
    a.push(rcx);
    a.anonymous_label();
    a.xor_(rcx, rdx);
    auto anon = a.bwd();
    a.je(anon);
    anon = a.fwd();
    a.js(anon);
    a.nop();
    a.anonymous_label();
    a.sub(eax, eax);
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x51, 0x48, 0x31, 0xD1, 0x74, 0xFB, 0x78, 0x01, 0x90, 0x29, 0xC0}, bytes,
               "test_anon_labels");
}

ICED_TEST(assembler_mem_seg_overrides) {
    CodeAssembler a(64);
    a.mov(ptr(rax), cl);
    a.mov(ptr(rax).es(), cl);
    a.mov(ptr(rax).cs(), cl);
    a.mov(ptr(rax).ss(), cl);
    a.mov(ptr(rax).ds(), cl);
    a.mov(ptr(rax).fs(), cl);
    a.mov(ptr(rax).gs(), cl);
    a.mov(ptr(rax), cl);
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x88, 0x08, 0x26, 0x88, 0x08, 0x2E, 0x88, 0x08, 0x36, 0x88, 0x08,
                     0x3E, 0x88, 0x08, 0x64, 0x88, 0x08, 0x65, 0x88, 0x08, 0x88, 0x08},
               bytes, "test_mem_seg_overrides");
}

ICED_TEST(assembler_mem_op_masks) {
    CodeAssembler a(64);
    a.set_prefer_vex(false);
    a.vmovups(ptr(rax + 0x10), xmm2);
    a.vmovups(ptr(rax + 0x10).k1(), xmm2);
    a.vmovups(ptr(rax + 0x10).k2(), xmm2);
    a.vmovups(ptr(rax + 0x10).k3(), xmm2);
    a.vmovups(ptr(rax + 0x10).k4(), xmm2);
    a.vmovups(ptr(rax + 0x10).k5(), xmm2);
    a.vmovups(ptr(rax + 0x10).k6(), xmm2);
    a.vmovups(ptr(rax + 0x10).k7(), xmm2);
    a.vmovups(ptr(rax + 0x10), xmm2);
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x62, 0xF1, 0x7C, 0x08, 0x11, 0x50, 0x01, 0x62, 0xF1, 0x7C, 0x09, 0x11, 0x50,
                     0x01, 0x62, 0xF1, 0x7C, 0x0A, 0x11, 0x50, 0x01, 0x62, 0xF1, 0x7C, 0x0B, 0x11,
                     0x50, 0x01, 0x62, 0xF1, 0x7C, 0x0C, 0x11, 0x50, 0x01, 0x62, 0xF1, 0x7C, 0x0D,
                     0x11, 0x50, 0x01, 0x62, 0xF1, 0x7C, 0x0E, 0x11, 0x50, 0x01, 0x62, 0xF1, 0x7C,
                     0x0F, 0x11, 0x50, 0x01, 0x62, 0xF1, 0x7C, 0x08, 0x11, 0x50, 0x01},
               bytes, "test_mem_op_masks");
}

ICED_TEST(assembler_reg_op_masks) {
    CodeAssembler a(64);
    a.set_prefer_vex(false);
    a.vmovups(xmm2, xmm3);
    a.vmovups(xmm2.k1(), xmm3);
    a.vmovups(xmm2.k2(), xmm3);
    a.vmovups(xmm2.k3(), xmm3);
    a.vmovups(xmm2.k4(), xmm3);
    a.vmovups(xmm2.k5(), xmm3);
    a.vmovups(xmm2.k6(), xmm3);
    a.vmovups(xmm2.k7(), xmm3);
    a.vmovups(xmm2.k7().z(), xmm3);
    a.vmovups(xmm2, xmm3);
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x62, 0xF1, 0x7C, 0x08, 0x10, 0xD3, 0x62, 0xF1, 0x7C, 0x09, 0x10, 0xD3,
                     0x62, 0xF1, 0x7C, 0x0A, 0x10, 0xD3, 0x62, 0xF1, 0x7C, 0x0B, 0x10, 0xD3,
                     0x62, 0xF1, 0x7C, 0x0C, 0x10, 0xD3, 0x62, 0xF1, 0x7C, 0x0D, 0x10, 0xD3,
                     0x62, 0xF1, 0x7C, 0x0E, 0x10, 0xD3, 0x62, 0xF1, 0x7C, 0x0F, 0x10, 0xD3,
                     0x62, 0xF1, 0x7C, 0x8F, 0x10, 0xD3, 0x62, 0xF1, 0x7C, 0x08, 0x10, 0xD3},
               bytes, "test_reg_op_masks");
}

ICED_TEST(assembler_reg_sae_er) {
    CodeAssembler a(64);
    a.set_prefer_vex(false);
    a.vcvttss2si(edx, xmm11);
    a.vcvttss2si(edx, xmm11.sae());
    a.vucomiss(xmm18, xmm3.sae());
    a.vcvtsi2ss(xmm2, xmm6, ebx);
    a.vcvtsi2ss(xmm2, xmm6, ebx.rn_sae());
    a.vcvtsi2ss(xmm2, xmm6, ebx.rd_sae());
    a.vcvtsi2ss(xmm2, xmm6, ebx.ru_sae());
    a.vcvtsi2ss(xmm2, xmm6, ebx.rz_sae());
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x62, 0xD1, 0x7E, 0x08, 0x2C, 0xD3, 0x62, 0xD1, 0x7E, 0x18, 0x2C, 0xD3,
                     0x62, 0xE1, 0x7C, 0x18, 0x2E, 0xD3, 0x62, 0xF1, 0x4E, 0x08, 0x2A, 0xD3,
                     0x62, 0xF1, 0x4E, 0x18, 0x2A, 0xD3, 0x62, 0xF1, 0x4E, 0x38, 0x2A, 0xD3,
                     0x62, 0xF1, 0x4E, 0x58, 0x2A, 0xD3, 0x62, 0xF1, 0x4E, 0x78, 0x2A, 0xD3},
               bytes, "test_reg_sae_er");
}

ICED_TEST(assembler_mem_ops_16) {
    CodeAssembler a(16);
    a.mov(ptr(0x1234), eax);
    a.mov(ax, ptr(0xFEDC));
    a.mov(ptr(bx), cl);
    a.mov(ptr(bp), cl);
    a.mov(ptr(bx + 1), cl);
    a.mov(ptr(bp - 1), cl);
    a.mov(ptr(bx + 0x1234), cl);
    a.mov(ptr(bp - 0x1234), cl);
    a.mov(ptr(bx + si), cl);
    a.mov(ptr(bx + si + 1), cl);
    a.mov(ptr(bx + si - 1), cl);
    a.mov(ptr(bp + di + 0x1234), cl);
    a.mov(ptr(bp + di - 0x1234), cl);
    a.mov(ptr((bp + di - 0x1234) - 10), cl);
    a.mov(ptr((bp + di - 0x1234) + 10), cl);
    auto bytes = a.assemble(0x1234);
    require_eq(Bytes{0x66, 0xA3, 0x34, 0x12, 0xA1, 0xDC, 0xFE, 0x88, 0x0F, 0x88, 0x4E, 0x00, 0x88,
                     0x4F, 0x01, 0x88, 0x4E, 0xFF, 0x88, 0x8F, 0x34, 0x12, 0x88, 0x8E, 0xCC, 0xED,
                     0x88, 0x08, 0x88, 0x48, 0x01, 0x88, 0x48, 0xFF, 0x88, 0x8B, 0x34, 0x12, 0x88,
                     0x8B, 0xCC, 0xED, 0x88, 0x8B, 0xC2, 0xED, 0x88, 0x8B, 0xD6, 0xED},
               bytes, "test_mem_ops_16");
}

ICED_TEST(assembler_mem_ops_32) {
    CodeAssembler a(32);
    a.mov(ptr(0x12345678), eax);
    a.mov(ax, ptr(0xFEDCBA98));
    a.mov(ptr(ecx), cl);
    a.mov(ptr(ecx + 123), cl);
    a.mov(ptr(ecx - 123), cl);
    a.mov(ptr(ecx * 1), cl);
    a.mov(ptr(ecx * 2), cl);
    a.mov(ptr(ecx * 2 + 123), cl);
    a.mov(ptr(ecx * 2 - 123), cl);
    a.mov(ptr(ecx + edx), cl);
    a.mov(ptr(ecx + edx * 1), cl);
    a.mov(ptr(ecx + edx * 2), cl);
    a.mov(ptr(ecx + edx * 4 + 123), cl);
    a.mov(ptr(ecx + edx * 8 - 123), cl);
    a.mov(ptr((ecx + edx * 8 - 123) - 10), cl);
    a.mov(ptr((ecx + edx * 8 - 123) + 10), cl);
    a.mov(ptr(2 * ecx), cl);
    a.vpgatherdd(xmm2.k1(), ptr(ecx + xmm4 * 4 + 1));
    a.vpgatherdd(xmm2.k2(), ptr(xmm4 * 4 + ecx - 1));
    a.vpgatherdd(xmm2.k3(), ptr(xmm4 + ecx + 1));
    a.vpgatherdd(xmm2.k4(), ptr(ecx + xmm4 - 1));
    auto bytes = a.assemble(0x12345678);
    require_eq(Bytes{0xA3, 0x78, 0x56, 0x34, 0x12, 0x66, 0xA1, 0x98, 0xBA, 0xDC, 0xFE, 0x88, 0x09, 0x88,
                     0x49, 0x7B, 0x88, 0x49, 0x85, 0x88, 0x0C, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x88, 0x0C,
                     0x4D, 0x00, 0x00, 0x00, 0x00, 0x88, 0x0C, 0x4D, 0x7B, 0x00, 0x00, 0x00, 0x88, 0x0C,
                     0x4D, 0x85, 0xFF, 0xFF, 0xFF, 0x88, 0x0C, 0x11, 0x88, 0x0C, 0x11, 0x88, 0x0C, 0x51,
                     0x88, 0x4C, 0x91, 0x7B, 0x88, 0x4C, 0xD1, 0x85, 0x88, 0x8C, 0xD1, 0x7B, 0xFF, 0xFF,
                     0xFF, 0x88, 0x4C, 0xD1, 0x8F, 0x88, 0x0C, 0x4D, 0x00, 0x00, 0x00, 0x00, 0x62, 0xF2,
                     0x7D, 0x09, 0x90, 0x94, 0xA1, 0x01, 0x00, 0x00, 0x00, 0x62, 0xF2, 0x7D, 0x0A, 0x90,
                     0x94, 0xA1, 0xFF, 0xFF, 0xFF, 0xFF, 0x62, 0xF2, 0x7D, 0x0B, 0x90, 0x94, 0x21, 0x01,
                     0x00, 0x00, 0x00, 0x62, 0xF2, 0x7D, 0x0C, 0x90, 0x94, 0x21, 0xFF, 0xFF, 0xFF, 0xFF},
               bytes, "test_mem_ops_32");
}

ICED_TEST(assembler_mem_ops_64) {
    CodeAssembler a(64);
    a.mov(ptr(0x123456789ABCDEF0), rax);
    a.mov(eax, ptr(0xF23456789ABCDEF1));
    a.mov(ptr(rcx), cl);
    a.mov(ptr(rcx + 123), cl);
    a.mov(ptr(rcx - 123), cl);
    a.mov(ptr(rcx * 1), cl);
    a.mov(ptr(rcx * 2), cl);
    a.mov(ptr(rcx * 2 + 123), cl);
    a.mov(ptr(rcx * 2 - 123), cl);
    a.mov(ptr(rcx + rdx), cl);
    a.mov(ptr(rcx + rdx * 1), cl);
    a.mov(ptr(rcx + rdx * 2), cl);
    a.mov(ptr(rcx + rdx * 4 + 123), cl);
    a.mov(ptr(rcx + rdx * 8 - 123), cl);
    a.mov(ptr((rcx + rdx * 8 - 123) - 10), cl);
    a.mov(ptr((rcx + rdx * 8 - 123) + 10), cl);
    a.mov(ptr(2 * rcx), cl);
    a.vpgatherdd(xmm2.k1(), ptr(rcx + xmm4 * 4 + 1));
    a.vpgatherdd(xmm2.k2(), ptr(xmm4 * 4 + rcx - 1));
    a.vpgatherdd(xmm2.k3(), ptr(xmm4 + rcx + 1));
    a.vpgatherdd(xmm2.k4(), ptr(rcx + xmm4 - 1));
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x48, 0xA3, 0xF0, 0xDE, 0xBC, 0x9A, 0x78, 0x56, 0x34, 0x12, 0xA1, 0xF1, 0xDE, 0xBC, 0x9A,
                     0x78, 0x56, 0x34, 0xF2, 0x88, 0x09, 0x88, 0x49, 0x7B, 0x88, 0x49, 0x85, 0x88, 0x0C, 0x0D,
                     0x00, 0x00, 0x00, 0x00, 0x88, 0x0C, 0x4D, 0x00, 0x00, 0x00, 0x00, 0x88, 0x0C, 0x4D, 0x7B,
                     0x00, 0x00, 0x00, 0x88, 0x0C, 0x4D, 0x85, 0xFF, 0xFF, 0xFF, 0x88, 0x0C, 0x11, 0x88, 0x0C,
                     0x11, 0x88, 0x0C, 0x51, 0x88, 0x4C, 0x91, 0x7B, 0x88, 0x4C, 0xD1, 0x85, 0x88, 0x8C, 0xD1,
                     0x7B, 0xFF, 0xFF, 0xFF, 0x88, 0x4C, 0xD1, 0x8F, 0x88, 0x0C, 0x4D, 0x00, 0x00, 0x00, 0x00,
                     0x62, 0xF2, 0x7D, 0x09, 0x90, 0x94, 0xA1, 0x01, 0x00, 0x00, 0x00, 0x62, 0xF2, 0x7D, 0x0A,
                     0x90, 0x94, 0xA1, 0xFF, 0xFF, 0xFF, 0xFF, 0x62, 0xF2, 0x7D, 0x0B, 0x90, 0x94, 0x21, 0x01,
                     0x00, 0x00, 0x00, 0x62, 0xF2, 0x7D, 0x0C, 0x90, 0x94, 0x21, 0xFF, 0xFF, 0xFF, 0xFF},
               bytes, "test_mem_ops_64");
}

ICED_TEST(assembler_label_mem_ops) {
    CodeAssembler a(64);
    auto lbl1 = a.create_label();
    auto lbl2 = a.create_label();
    a.nop();
    a.set_label(lbl1);
    a.int1();
    a.lea(rax, ptr(lbl1));
    a.lea(rax, ptr(lbl2));
    a.int3();
    a.set_label(lbl2);
    a.db(Bytes{0x12, 0x34, 0x56, 0x78});
    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x90, 0xF1, 0x48, 0x8D, 0x05, 0xF8, 0xFF, 0xFF, 0xFF, 0x48, 0x8D,
                     0x05, 0x01, 0x00, 0x00, 0x00, 0xCC, 0x12, 0x34, 0x56, 0x78},
               bytes, "test_label_mem_ops");
}

ICED_TEST(assembler_zero_bytes) {
    CodeAssembler a(64);

    auto lblf = a.create_label();
    auto lbll = a.create_label();
    auto lbl1 = a.create_label();
    auto lbl2 = a.create_label();

    a.set_label(lblf);
    a.zero_bytes();

    a.je(lbl1);
    a.je(lbl2);
    a.set_label(lbl1);
    a.zero_bytes();
    a.set_label(lbl2);
    a.nop();
    a.lock().rep().zero_bytes();

    a.set_label(lbll);
    a.zero_bytes();

    auto bytes = a.assemble(0x123456789ABCDEF0);
    require_eq(Bytes{0x74, 0x02, 0x74, 0x00, 0x90}, bytes, "test_zero_bytes");
}

ICED_TEST(assembler_nop_lengths) {
    for (unsigned bits : {16u, 32u, 64u}) {
        for (size_t n = 0; n <= 128; ++n) {
            CodeAssembler a(bits);
            a.nops_with_size(n);
            auto bytes = a.assemble(0x123456789ABCDEF0);
            require_eq(n, bytes.size(), "NOP length");
            Decoder decoder(bits, bytes, 0, 0);
            while (decoder.position() < bytes.size()) {
                DecoderError error{};
                auto ins = decoder.decode_out(error);
                require(error == DecoderError::NONE && ins.mnemonic() == Mnemonic::NOP, "NOP decoding");
            }
        }
    }
}

ICED_TEST(assembler_label_ip_and_reset) {
    for (unsigned bits : {16u, 32u, 64u}) {
        CodeAssembler a(bits);
        auto label = a.create_label();
        auto unknown = a.create_label();
        a.nop();
        a.nop();
        a.nop();
        a.set_label(label);
        a.nop();
        auto result =
            a.assemble_options(0x123456789ABCDEF0, BlockEncoderOptions::RETURN_NEW_INSTRUCTION_OFFSETS);
        require_eq(uint64_t{0x123456789ABCDEF3}, result.label_ip(label), "label offset");
        bool threw = false;
        try {
            (void)result.label_ip(unknown);
        } catch (const std::invalid_argument &) {
            threw = true;
        }
        require(threw, "unassigned label");
        auto list = a.take_instructions();
        require_eq(size_t{4}, list.size(), "take instructions");
        require(a.assemble(0).empty(), "take must reset");
        a.lock();
        threw = false;
        try {
            (void)a.assemble(0);
        } catch (const std::exception &) {
            threw = true;
        }
        require(threw, "dangling prefix");
        a.reset();
        require(a.assemble(0).empty(), "reset must clear prefixes");
    }
}
template <class F> void expect_error(F action) {
    try {
        action();
    } catch (const std::exception &) {
        return;
    }
    test::fail("assembler accepted invalid input");
}

ICED_TEST(assembler_data_directives) {
    // Exercise lengths on either side of each 16-byte declaration boundary.
    auto check = []<class T>(auto emit) {
        std::vector<T> values(64 / sizeof(T));
        Bytes raw(64);
        for (size_t j = 0; j < raw.size(); ++j)
            raw[j] = uint8_t(119 * j + 245);
        std::memcpy(values.data(), raw.data(), raw.size());
        for (size_t n = 0; n <= values.size(); ++n) {
            CodeAssembler a(64);
            emit(a, std::span<const T>(values).first(n));
            require_eq(Bytes(raw.begin(), raw.begin() + n * sizeof(T)), a.assemble(0x1234),
                       "data round trip");
        }
        CodeAssembler a(64);
        expect_error([&] { emit(a.lock(), std::span<const T>{}); });
    };
    check.operator()<uint8_t>([](auto &a, auto data) { a.db(data); });
    check.operator()<int8_t>([](auto &a, auto data) { a.db_i(data); });
    check.operator()<uint16_t>([](auto &a, auto data) { a.dw(data); });
    check.operator()<int16_t>([](auto &a, auto data) { a.dw_i(data); });
    check.operator()<uint32_t>([](auto &a, auto data) { a.dd(data); });
    check.operator()<int32_t>([](auto &a, auto data) { a.dd_i(data); });
    check.operator()<float>([](auto &a, auto data) { a.dd_f32(data); });
    check.operator()<uint64_t>([](auto &a, auto data) { a.dq(data); });
    check.operator()<int64_t>([](auto &a, auto data) { a.dq_i(data); });
    check.operator()<double>([](auto &a, auto data) { a.dq_f64(data); });
}

ICED_TEST(assembler_state_and_errors) {
    expect_error([] { CodeAssembler bad(1); });
    CodeAssembler a(64);
    require(a.prefer_vex() && a.prefer_short_branch(), "default preferences");
    require(a.assemble(0).empty(), "empty block");
    a.int3();
    a.nop();
    require_eq(Bytes{0xCC, 0x90}, a.assemble(0), "first assembly");
    a.rdtsc();
    require_eq(Bytes{0xCC, 0x90, 0x0F, 0x31}, a.assemble(0), "retains instructions");
    a.reset();
    expect_error([&] { (void)a.bwd(); });
    CodeLabel empty{};
    expect_error([&] { a.set_label(empty); });
    auto label = a.create_label(), second = a.create_label();
    a.set_label(label);
    expect_error([&] { a.set_label(second); });
    a.nop();
    expect_error([&] { a.set_label(label); });
    a.anonymous_label();
    expect_error([&] { a.anonymous_label(); });
    a.set_label(second);
    expect_error([&] { a.nop(); });
    a.reset();
    expect_error([&] { a.notrack().nops_with_size(0); });
    a.reset();
    expect_error([&] { a.pop(cs); });
    a.reset();
    a.aaa();
    expect_error([&] { (void)a.assemble(0); });
    a.reset();
    a.push(cs);
    expect_error([&] { (void)a.assemble(0); });
    a.reset();
    a.nop();
    auto target = a.create_label();
    a.set_label(target);
    a.add_instruction(InstructionFactory::with1(Code::POP_R64, Register::RDX));
    a.int3();
    a.je(target);
    require_eq(Bytes{0x90, 0x5A, 0xCC, 0x74, 0xFC}, a.assemble(0x1000), "mixed assembly");
}

ICED_TEST(assembler_mode_dependent_forms) {
    for (unsigned bits : {16u, 32u, 64u}) {
        CodeAssembler a(bits);
        a.xlatb();
        require_eq(Bytes{0xD7}, a.assemble(0), "xlat");
        a.reset();
        auto here = a.create_label();
        a.set_label(here);
        a.xbegin(here);
        auto code = a.assemble(0x1000);
        require_eq(0x1000ULL, Decoder(bits, code, 0x1000).decode().value().near_branch_target(),
                   "XBEGIN label");
        a.reset();
        a.xbegin(uint64_t{12752});
        code = a.assemble(0);
        require_eq(12752ULL, Decoder(bits, code).decode().value().near_branch_target(), "XBEGIN target");
        if (bits == 64)
            continue;
        a.reset();
        auto offset = bits == 16 ? 0x5678 : 0x56789ABC;
        a.call_far(0x1234, offset);
        a.jmp_far(0x1234, offset);
        require_eq(bits == 16 ? Bytes{0x9A, 0x78, 0x56, 0x34, 0x12, 0xEA, 0x78, 0x56, 0x34, 0x12}
                              : Bytes{0x9A, 0xBC, 0x9A, 0x78, 0x56, 0x34, 0x12, 0xEA, 0xBC, 0x9A, 0x78, 0x56,
                                      0x34, 0x12},
                   a.assemble(0), "far offsets");
    }
    CodeAssembler a(64);
    a.evex().vaddpd(xmm1, xmm2, xmm3);
    a.vaddpd(xmm1, xmm2, xmm3);
    a.set_prefer_vex(false);
    a.vex().vaddpd(xmm1, xmm2, xmm3);
    a.vaddpd(xmm1, xmm2, xmm3);
    require_eq(Bytes{0x62, 0xF1, 0xED, 0x08, 0x58, 0xCB, 0xC5, 0xE9, 0x58, 0xCB,
                     0xC5, 0xE9, 0x58, 0xCB, 0x62, 0xF1, 0xED, 0x08, 0x58, 0xCB},
               a.assemble(0), "single-use VEX and EVEX overrides");
}
} // namespace
