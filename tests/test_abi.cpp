#include "cppabi/abi.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace cppabi;

int g_tests_passed = 0;

void pass(const char* name) {
    ++g_tests_passed;
    std::cout << "[PASS] " << name << '\n';
}

std::shared_ptr<RecordDecl> make_pod8(std::vector<ScopeEntry> scopes = {}) {
    auto r = RecordDecl::create("Pod8", RecordKind::Struct, std::move(scopes));
    r->add_field("a", Type::i32());
    r->add_field("b", Type::i32());
    return r;
}

std::shared_ptr<RecordDecl> make_has_dtor8(std::vector<ScopeEntry> scopes = {}) {
    auto r = RecordDecl::create("HasDtor8", RecordKind::Struct, std::move(scopes));
    r->add_field("a", Type::i32());
    r->add_field("b", Type::i32());
    MethodDecl dtor;
    dtor.name = "~HasDtor8";
    dtor.kind = FunctionKind::Destructor;
    r->add_method(std::move(dtor));
    return r;
}

std::shared_ptr<RecordDecl> make_has_ctor8(std::vector<ScopeEntry> scopes = {}) {
    auto r = RecordDecl::create("HasCtor8", RecordKind::Struct, std::move(scopes));
    r->add_field("a", Type::i32());
    r->add_field("b", Type::i32());
    MethodDecl ctor;
    ctor.kind = FunctionKind::Constructor;
    ctor.params = {Type::i32()};
    r->add_method(std::move(ctor));
    return r;
}

std::shared_ptr<RecordDecl> make_has_copy8(std::vector<ScopeEntry> scopes = {}) {
    auto r = RecordDecl::create("HasCopy8", RecordKind::Struct, std::move(scopes));
    r->add_field("a", Type::i32());
    r->add_field("b", Type::i32());
    MethodDecl copy_ctor;
    copy_ctor.kind = FunctionKind::Constructor;
    copy_ctor.params = {Type::lvalue_ref(Type::const_(Type::record(r)))};
    r->add_method(std::move(copy_ctor));
    return r;
}

void test_itanium_primitives_and_free_functions() {
    ItaniumMangler lp64(DataModel::LP64);
    ItaniumMangler llp64(DataModel::LLP64);

    const FunctionDecl types_fn = FunctionDecl::free(
        "f_types",
        Type::void_t(),
        {
            Type::bool_t(),
            Type::char_t(),
            Type::i8(),
            Type::u8(),
            Type::i16(),
            Type::u16(),
            Type::i32(),
            Type::u32(),
            Type::long_t(),
            Type::ulong_t(),
            Type::long_long(),
            Type::ulong_long(),
            Type::f32(),
            Type::f64(),
        });
    assert(lp64.mangle_function(types_fn) == "_Z7f_typesbcahstijlmxyfd");

    const FunctionDecl i64_fn = FunctionDecl::free(
        "f_i64",
        Type::void_t(),
        {Type::i64(), Type::u64(), Type::usize()});
    assert(lp64.mangle_function(i64_fn) == "_Z5f_i64lmm");
    assert(llp64.mangle_function(i64_fn) == "_Z5f_i64xyy");

    const FunctionDecl zero_fn = FunctionDecl::free("zero", Type::void_t(), {});
    assert(lp64.mangle_function(zero_fn) == "_Z4zerov");

    const FunctionDecl var0 = FunctionDecl::free("var0", Type::void_t(), {}, {}, true);
    const FunctionDecl var1 = FunctionDecl::free("var1", Type::void_t(), {Type::i32()}, {}, true);
    assert(lp64.mangle_function(var0) == "_Z4var0z");
    assert(lp64.mangle_function(var1) == "_Z4var1iz");

    const FunctionDecl std_fn = FunctionDecl::free("free_fn", Type::void_t(), {Type::i32()}, make_namespaces({"std"}));
    assert(lp64.mangle_function(std_fn) == "_ZSt7free_fni");

    pass("test_itanium_primitives_and_free_functions");
}

void test_itanium_substitutions_and_namespaces() {
    ItaniumMangler m(DataModel::LP64);

    assert(ItaniumMangler::format_substitution(0) == "S_");
    assert(ItaniumMangler::format_substitution(1) == "S0_");
    assert(ItaniumMangler::format_substitution(10) == "S9_");
    assert(ItaniumMangler::format_substitution(11) == "SA_");
    assert(ItaniumMangler::format_substitution(36) == "SZ_");
    assert(ItaniumMangler::format_substitution(37) == "S10_");

    const Type cint = Type::const_(Type::i32());
    const Type pcint = Type::pointer(cint);
    const Type pint = Type::pointer(Type::i32());

    assert(m.mangle_function(FunctionDecl::free("f_sub_const_int", Type::void_t(), {pcint, pcint})) ==
           "_Z15f_sub_const_intPKiS0_");
    assert(m.mangle_function(FunctionDecl::free("f_sub_ptr_int", Type::void_t(), {pint, pint})) ==
           "_Z13f_sub_ptr_intPiS_");
    assert(m.mangle_function(FunctionDecl::free(
               "sub_cv2",
               Type::void_t(),
               {Type::lvalue_ref(cint), Type::lvalue_ref(cint), pcint, pint})) ==
           "_Z7sub_cv2RKiS0_PS_Pi");

    auto pod8 = make_pod8(make_namespaces({"ns"}));
    auto nt8 = RecordDecl::create("NonTrivial8", RecordKind::Struct, make_namespaces({"ns"}));
    assert(m.mangle_function(FunctionDecl::free(
               "f_sub_const_struct",
               Type::void_t(),
               {Type::lvalue_ref(Type::const_(Type::record(pod8))),
                Type::lvalue_ref(Type::const_(Type::record(pod8))),
                Type::pointer(Type::record(pod8))})) ==
           "_Z18f_sub_const_structRKN2ns4Pod8ES2_PS0_");

    assert(m.mangle_function(FunctionDecl::free(
               "f_sub_ns",
               Type::void_t(),
               {Type::record(pod8), Type::record(nt8)})) ==
           "_Z8f_sub_nsN2ns4Pod8ENS_11NonTrivial8E");

    const Type fn_ptr = Type::pointer(Type::function(Type::i32(), {pcint, pcint}));
    assert(m.mangle_function(FunctionDecl::free("fn_ptr_sub", Type::void_t(), {fn_ptr, fn_ptr})) ==
           "_Z10fn_ptr_subPFiPKiS0_ES2_");

    auto std_foo = RecordDecl::create("Foo", RecordKind::Struct, make_namespaces({"std"}));
    FunctionDecl foo_bar;
    foo_bar.kind = FunctionKind::Member;
    foo_bar.owner = std_foo;
    foo_bar.name = "bar";
    foo_bar.this_cv = CvQualifiers{true, false};
    foo_bar.params = {Type::lvalue_ref(Type::const_(Type::record(std_foo)))};
    assert(m.mangle_function(foo_bar) == "_ZNKSt3Foo3barERKS_");

    // Array pointers / references and top-level parameter CV stripping
    const Type arr4_int = Type::array(Type::i32(), 4);
    const Type arr4_cint = Type::array(cint, 4);
    assert(m.mangle_function(FunctionDecl::free(
               "f_arr",
               Type::void_t(),
               {Type::pointer(arr4_int),
                Type::lvalue_ref(arr4_cint),
                Type::const_(pint),
                cint})) ==
           "_Z5f_arrPA4_iRA4_KiPii");

    pass("test_itanium_substitutions_and_namespaces");
}

void test_itanium_methods_ctors_dtors() {
    ItaniumMangler m(DataModel::LP64);
    auto base = RecordDecl::create("Base", RecordKind::Struct, make_namespaces({"ns"}));

    FunctionDecl ctor;
    ctor.kind = FunctionKind::Constructor;
    ctor.owner = base;
    ctor.params = {Type::i32()};
    ctor.ctor_dtor_variant = CtorDtorVariant::Complete;
    assert(m.mangle_function(ctor) == "_ZN2ns4BaseC1Ei");
    ctor.ctor_dtor_variant = CtorDtorVariant::BaseSubobject;
    assert(m.mangle_function(ctor) == "_ZN2ns4BaseC2Ei");

    FunctionDecl dtor;
    dtor.kind = FunctionKind::Destructor;
    dtor.owner = base;
    dtor.ctor_dtor_variant = CtorDtorVariant::Complete;
    assert(m.mangle_function(dtor) == "_ZN2ns4BaseD1Ev");
    dtor.ctor_dtor_variant = CtorDtorVariant::BaseSubobject;
    assert(m.mangle_function(dtor) == "_ZN2ns4BaseD2Ev");
    dtor.ctor_dtor_variant = CtorDtorVariant::Deleting;
    assert(m.mangle_function(dtor) == "_ZN2ns4BaseD0Ev");

    auto rq = RecordDecl::create("RefQual", RecordKind::Struct);
    FunctionDecl m_lref;
    m_lref.kind = FunctionKind::Member;
    m_lref.owner = rq;
    m_lref.name = "lref";
    m_lref.ref_qualifier = RefQualifier::LValue;
    assert(m.mangle_function(m_lref) == "_ZNR7RefQual4lrefEv");

    m_lref.name = "clref";
    m_lref.this_cv = CvQualifiers{true, false};
    assert(m.mangle_function(m_lref) == "_ZNKR7RefQual5clrefEv");

    m_lref.name = "rref";
    m_lref.this_cv = {};
    m_lref.ref_qualifier = RefQualifier::RValue;
    assert(m.mangle_function(m_lref) == "_ZNO7RefQual4rrefEv");

    FunctionDecl cv_m;
    cv_m.kind = FunctionKind::Member;
    cv_m.owner = rq;
    cv_m.name = "cv_method";
    cv_m.this_cv = CvQualifiers{true, true};
    assert(m.mangle_function(cv_m) == "_ZNVK7RefQual9cv_methodEv");

    pass("test_itanium_methods_ctors_dtors");
}

void test_msvc_mangler() {
    MsvcMangler m;

    const FunctionDecl types_fn = FunctionDecl::free(
        "f_types",
        Type::void_t(),
        {
            Type::bool_t(),
            Type::char_t(),
            Type::i8(),
            Type::u8(),
            Type::i16(),
            Type::u16(),
            Type::i32(),
            Type::u32(),
            Type::long_t(),
            Type::ulong_t(),
            Type::i64(),
            Type::u64(),
            Type::f32(),
            Type::f64(),
        });
    assert(m.mangle_function(types_fn) == "?f_types@@YAX_NDCEFGHIJK_J_KMN@Z");

    const Type cint = Type::const_(Type::i32());
    const Type pcint = Type::pointer(cint);
    const Type pint = Type::pointer(Type::i32());

    // Return type enters name backref table, NOT type backref table.
    assert(m.mangle_function(FunctionDecl::free("ret_ptr_sub", pint, {pint, pint})) ==
           "?ret_ptr_sub@@YAPEAHPEAH0@Z");
    assert(m.mangle_function(FunctionDecl::free("ret_cptr_sub", pcint, {pcint, pint})) ==
           "?ret_cptr_sub@@YAPEBHPEBHPEAH@Z");
    assert(m.mangle_function(FunctionDecl::free("ret_bool_sub", Type::bool_t(), {Type::bool_t(), Type::bool_t()})) ==
           "?ret_bool_sub@@YA_N_N0@Z");

    auto pod8 = make_pod8(make_namespaces({"ns"}));
    assert(m.mangle_function(FunctionDecl::free(
               "f_sub_const_struct",
               Type::void_t(),
               {Type::lvalue_ref(Type::const_(Type::record(pod8))),
                Type::lvalue_ref(Type::const_(Type::record(pod8))),
                Type::pointer(Type::record(pod8))})) ==
           "?f_sub_const_struct@@YAXAEBUPod8@ns@@0PEAU12@@Z");

    assert(m.mangle_function(FunctionDecl::free(
               "pod_and_ptr",
               Type::void_t(),
               {Type::pointer(Type::record(pod8)),
                Type::pointer(Type::record(pod8)),
                Type::lvalue_ref(Type::const_(Type::record(pod8))),
                Type::lvalue_ref(Type::const_(Type::record(pod8)))})) ==
           "?pod_and_ptr@@YAXPEAUPod8@ns@@0AEBU12@1@Z");

    assert(m.mangle_function(FunctionDecl::free(
               "ret_pod8",
               Type::record(pod8),
               {Type::record(pod8)})) ==
           "?ret_pod8@@YA?AUPod8@ns@@U12@@Z");

    const Type fn_ptr = Type::pointer(Type::function(Type::i32(), {pcint, pcint}));
    assert(m.mangle_function(FunctionDecl::free("fn_ptr_sub", Type::void_t(), {fn_ptr, fn_ptr})) ==
           "?fn_ptr_sub@@YAXP6AHPEBH0@Z1@Z");

    // Arrays, const pointer parameter, variadics
    assert(m.mangle_function(FunctionDecl::free(
               "f_arr",
               Type::void_t(),
               {Type::pointer(Type::array(Type::i32(), 4)),
                Type::lvalue_ref(Type::array(cint, 4)),
                Type::const_(pint),
                cint})) ==
           "?f_arr@@YAXPEAY03HAEAY03$$CBHQEAHH@Z");

    assert(m.mangle_function(FunctionDecl::free("var0", Type::void_t(), {}, {}, true)) == "?var0@@YAXZZ");
    assert(m.mangle_function(FunctionDecl::free("var1", Type::void_t(), {Type::i32()}, {}, true)) == "?var1@@YAXHZZ");

    // Member access, CV, virtual, static, ref-qualifiers, ctors, dtors, vftable
    auto s = RecordDecl::create("S", RecordKind::Struct);
    FunctionDecl meth;
    meth.kind = FunctionKind::Member;
    meth.owner = s;
    meth.name = "pub_m";
    assert(m.mangle_function(meth) == "?pub_m@S@@QEAAXXZ");

    meth.name = "pub_cm";
    meth.this_cv = CvQualifiers{true, false};
    assert(m.mangle_function(meth) == "?pub_cm@S@@QEBAXXZ");

    meth.name = "pub_vm";
    meth.this_cv = CvQualifiers{false, true};
    assert(m.mangle_function(meth) == "?pub_vm@S@@QECAXXZ");

    meth.name = "pub_cvm";
    meth.this_cv = CvQualifiers{true, true};
    assert(m.mangle_function(meth) == "?pub_cvm@S@@QEDAXXZ");

    meth.name = "pub_cvirt";
    meth.this_cv = CvQualifiers{true, false};
    meth.is_virtual = true;
    assert(m.mangle_function(meth) == "?pub_cvirt@S@@UEBAXXZ");

    meth.name = "prot_virt";
    meth.this_cv = {};
    meth.access = AccessSpecifier::Protected;
    assert(m.mangle_function(meth) == "?prot_virt@S@@MEAAXXZ");

    meth.name = "priv_m";
    meth.is_virtual = false;
    meth.access = AccessSpecifier::Private;
    assert(m.mangle_function(meth) == "?priv_m@S@@AEAAXXZ");

    meth.kind = FunctionKind::StaticMember;
    meth.name = "pub_stat";
    meth.access = AccessSpecifier::Public;
    assert(m.mangle_function(meth) == "?pub_stat@S@@SAXXZ");

    auto copy_rec = make_has_copy8(make_namespaces({"ns"}));
    FunctionDecl copy_ctor = FunctionDecl::from_method(copy_rec, copy_rec->methods[0]);
    assert(m.mangle_function(copy_ctor) == "??0HasCopy8@ns@@QEAA@AEBU01@@Z");

    FunctionDecl dtor;
    dtor.kind = FunctionKind::Destructor;
    dtor.owner = copy_rec;
    dtor.is_virtual = true;
    assert(m.mangle_function(dtor) == "??1HasCopy8@ns@@UEAA@XZ");

    dtor.ctor_dtor_variant = CtorDtorVariant::Deleting;
    assert(m.mangle_function(dtor) == "??_GHasCopy8@ns@@UEAAPEAXI@Z");
    assert(m.mangle_vtable(*copy_rec) == "??_7HasCopy8@ns@@6B@");

    pass("test_msvc_mangler");
}

void test_class_layout_and_vtable() {
    // 1. Empty struct & EBO
    auto empty = RecordDecl::create("Empty", RecordKind::Struct);
    const ClassLayout empty_it = compute_class_layout(*empty, TargetAbi::ItaniumX64);
    assert(empty_it.is_empty);
    assert(empty_it.size == 1);
    assert(empty_it.alignment == 1);

    auto empty_der = RecordDecl::create("EmptyDer", RecordKind::Struct);
    empty_der->base = empty;
    empty_der->add_field("x", Type::i32());
    const ClassLayout empty_der_it = compute_class_layout(*empty_der, TargetAbi::ItaniumX64);
    assert(!empty_der_it.is_empty);
    assert(empty_der_it.size == 4);
    assert(empty_der_it.alignment == 4);
    assert(empty_der_it.fields[0].offset == 0);

    // 2. Single inheritance with vptr, field alignment, tail padding difference, and vtable slots
    auto base = RecordDecl::create("Base", RecordKind::Struct, make_namespaces({"ns"}));
    base->add_field("x", Type::i32());
    base->add_method(MethodDecl{
        "~Base", FunctionKind::Destructor, Type::void_t(), {}, {}, RefQualifier::None,
        AccessSpecifier::Public, /*is_virtual=*/true});
    base->add_method(MethodDecl{
        "foo", FunctionKind::Member, Type::i32(), {Type::i32()},
        CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, /*is_virtual=*/true});
    base->add_method(MethodDecl{
        "bar", FunctionKind::Member, Type::void_t(), {},
        {}, RefQualifier::None, AccessSpecifier::Public, /*is_virtual=*/true});

    const ClassLayout base_it = compute_class_layout(*base, TargetAbi::ItaniumX64);
    assert(base_it.has_vptr);
    assert(base_it.vptr_offset == 0);
    assert(base_it.fields[0].offset == 8);
    assert(base_it.data_size == 12);
    assert(base_it.size == 16);
    assert(base_it.alignment == 8);
    assert(base_it.vtable.has_vtable);
    assert(base_it.vtable.metadata_prefix_slots == 2);
    assert(base_it.vtable.address_point_byte_offset == 16);
    assert(base_it.vtable.vtable_symbol == "_ZTVN2ns4BaseE");
    assert(base_it.vtable.slots.size() == 4);
    assert(base_it.vtable.slots[0].kind == VTableSlotKind::CompleteDtor);
    assert(base_it.vtable.slots[0].mangled_symbol == "_ZN2ns4BaseD1Ev");
    assert(base_it.vtable.slots[1].kind == VTableSlotKind::DeletingDtor);
    assert(base_it.vtable.slots[1].mangled_symbol == "_ZN2ns4BaseD0Ev");
    assert(base_it.vtable.slots[2].method_name == "foo");
    assert(base_it.vtable.slots[2].slot_index == 2);
    assert(base_it.vtable.slots[2].byte_offset == 16);
    assert(base_it.vtable.slots[2].mangled_symbol == "_ZNK2ns4Base3fooEi");
    assert(base_it.vtable.slots[3].method_name == "bar");
    assert(base_it.vtable.slots[3].slot_index == 3);
    assert(base_it.vtable.slots[3].byte_offset == 24);

    const ClassLayout base_ms = compute_class_layout(*base, TargetAbi::MsvcX64);
    assert(base_ms.has_vptr);
    assert(base_ms.vptr_offset == 0);
    assert(base_ms.fields[0].offset == 8);
    assert(base_ms.size == 16);
    assert(base_ms.data_size == 16);
    assert(base_ms.vtable.metadata_prefix_slots == 0);
    assert(base_ms.vtable.address_point_byte_offset == 0);
    assert(base_ms.vtable.vtable_symbol == "??_7Base@ns@@6B@");
    assert(base_ms.vtable.slots.size() == 3);
    assert(base_ms.vtable.slots[0].kind == VTableSlotKind::ScalarDeletingDtor);
    assert(base_ms.vtable.slots[0].mangled_symbol == "??_GBase@ns@@UEAAPEAXI@Z");
    assert(base_ms.vtable.slots[1].mangled_symbol == "?foo@Base@ns@@UEBAHH@Z");
    assert(base_ms.vtable.slots[2].mangled_symbol == "?bar@Base@ns@@UEAAXXZ");

    // Derived class overriding `foo`, inheriting `bar`, adding `baz`, and adding `int c`
    auto derived = RecordDecl::create("Derived", RecordKind::Struct, make_namespaces({"ns"}));
    derived->base = base;
    derived->add_field("c", Type::i32());
    derived->add_method(MethodDecl{
        "~Derived", FunctionKind::Destructor, Type::void_t(), {}, {}, RefQualifier::None,
        AccessSpecifier::Public, /*is_virtual=*/true, /*is_override=*/true});
    derived->add_method(MethodDecl{
        "foo", FunctionKind::Member, Type::i32(), {Type::i32()},
        CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public,
        /*is_virtual=*/true, /*is_override=*/true});
    derived->add_method(MethodDecl{
        "baz", FunctionKind::Member, Type::void_t(), {},
        {}, RefQualifier::None, AccessSpecifier::Public, /*is_virtual=*/true});

    const ClassLayout der_it = compute_class_layout(*derived, TargetAbi::ItaniumX64);
    // Itanium reuses Base's 4 bytes of tail padding (offset 12..16).
    assert(der_it.has_vptr);
    assert(der_it.vptr_offset == 0);
    assert(der_it.base_offset == 0);
    assert(der_it.fields[0].offset == 12);
    assert(der_it.size == 16);
    assert(der_it.vtable.slots.size() == 5);
    assert(der_it.vtable.slots[0].mangled_symbol == "_ZN2ns7DerivedD1Ev");
    assert(der_it.vtable.slots[1].mangled_symbol == "_ZN2ns7DerivedD0Ev");
    assert(der_it.vtable.slots[2].is_override);
    assert(der_it.vtable.slots[2].defining_class_name == "Derived");
    assert(der_it.vtable.slots[2].mangled_symbol == "_ZNK2ns7Derived3fooEi");
    assert(!der_it.vtable.slots[3].is_override);
    assert(der_it.vtable.slots[3].defining_class_name == "Base");
    assert(der_it.vtable.slots[3].mangled_symbol == "_ZN2ns4Base3barEv");
    assert(der_it.vtable.slots[4].method_name == "baz");
    assert(der_it.vtable.slots[4].slot_index == 4);
    assert(der_it.vtable.slots[4].byte_offset == 32);
    assert(der_it.vtable.slots[4].mangled_symbol == "_ZN2ns7Derived3bazEv");

    const ClassLayout der_ms = compute_class_layout(*derived, TargetAbi::MsvcX64);
    // MSVC does not reuse Base's tail padding -> `c` starts at offset 16, size == 24.
    assert(der_ms.has_vptr);
    assert(der_ms.vptr_offset == 0);
    assert(der_ms.fields[0].offset == 16);
    assert(der_ms.size == 24);
    assert(der_ms.vtable.slots.size() == 4);
    assert(der_ms.vtable.slots[0].mangled_symbol == "??_GDerived@ns@@UEAAPEAXI@Z");
    assert(der_ms.vtable.slots[1].mangled_symbol == "?foo@Derived@ns@@UEBAHH@Z");
    assert(der_ms.vtable.slots[2].mangled_symbol == "?bar@Base@ns@@UEAAXXZ");
    assert(der_ms.vtable.slots[3].mangled_symbol == "?baz@Derived@ns@@UEAAXXZ");

    // 3. Non-polymorphic base + polymorphic derived places vptr at 0 and base at 8.
    auto non_poly_base = RecordDecl::create("NonPolyBase", RecordKind::Struct);
    non_poly_base->add_field("a", Type::i32());
    auto poly_from_non_poly = RecordDecl::create("PolyFromNonPoly", RecordKind::Struct);
    poly_from_non_poly->base = non_poly_base;
    poly_from_non_poly->add_field("b", Type::i32());
    poly_from_non_poly->add_method(MethodDecl{
        "f", FunctionKind::Member, Type::void_t(), {}, {}, RefQualifier::None,
        AccessSpecifier::Public, /*is_virtual=*/true});

    const ClassLayout pnp_it = compute_class_layout(*poly_from_non_poly, TargetAbi::ItaniumX64);
    assert(pnp_it.vptr_offset == 0);
    assert(pnp_it.base_offset == 8);
    assert(pnp_it.fields[0].offset == 12);
    assert(pnp_it.size == 16);

    pass("test_class_layout_and_vtable");
}

void test_calling_conventions_and_sret() {
    auto pod8 = make_pod8(make_namespaces({"ns"}));
    auto dtor8 = make_has_dtor8(make_namespaces({"ns"}));
    auto ctor8 = make_has_ctor8();
    auto copy8 = make_has_copy8();

    // Critical requirement: 8-byte POD struct vs 8-byte struct with destructor in Itanium x64 & MSVC x64!
    {
        const FunctionDecl free_pod = FunctionDecl::free("free_pod", Type::record(pod8), {Type::record(pod8)});
        const FunctionDecl free_dtor = FunctionDecl::free("free_dtor", Type::record(dtor8), {Type::record(dtor8)});

        // Itanium x64
        const CallAbiInfo it_pod = compute_call_abi(free_pod, TargetAbi::ItaniumX64);
        assert(!it_pod.return_loc.uses_sret);
        assert(it_pod.return_loc.kind == ReturnKind::DirectRegister);
        assert(it_pod.return_loc.registers == std::vector<Register>{Register::RAX});
        assert(it_pod.args.size() == 1);
        assert(it_pod.args[0].kind == ArgPassingKind::DirectRegister);
        assert(it_pod.args[0].registers == std::vector<Register>{Register::RDI});

        const CallAbiInfo it_dtor = compute_call_abi(free_dtor, TargetAbi::ItaniumX64);
        assert(it_dtor.return_loc.uses_sret);
        assert(it_dtor.return_loc.kind == ReturnKind::IndirectSRet);
        assert(it_dtor.args.size() == 2);
        assert(it_dtor.args[0].role == ArgRole::SRet);
        assert(it_dtor.args[0].registers == std::vector<Register>{Register::RDI});
        assert(it_dtor.args[1].role == ArgRole::Explicit);
        assert(it_dtor.args[1].kind == ArgPassingKind::IndirectByPointer);
        assert(it_dtor.args[1].registers == std::vector<Register>{Register::RSI});

        // MSVC x64
        const CallAbiInfo ms_pod = compute_call_abi(free_pod, TargetAbi::MsvcX64);
        assert(!ms_pod.return_loc.uses_sret);
        assert(ms_pod.return_loc.kind == ReturnKind::DirectRegister);
        assert(ms_pod.return_loc.registers == std::vector<Register>{Register::RAX});
        assert(ms_pod.args.size() == 1);
        assert(ms_pod.args[0].kind == ArgPassingKind::DirectRegister);
        assert(ms_pod.args[0].registers == std::vector<Register>{Register::RCX});

        const CallAbiInfo ms_dtor = compute_call_abi(free_dtor, TargetAbi::MsvcX64);
        assert(ms_dtor.return_loc.uses_sret);
        assert(ms_dtor.return_loc.kind == ReturnKind::IndirectSRet);
        assert(ms_dtor.args.size() == 2);
        assert(ms_dtor.args[0].role == ArgRole::SRet);
        assert(ms_dtor.args[0].registers == std::vector<Register>{Register::RCX});
        assert(ms_dtor.args[1].role == ArgRole::Explicit);
        assert(ms_dtor.args[1].kind == ArgPassingKind::DirectRegister); // MSVC passes trivial-copy dtor8 param in RDX
        assert(ms_dtor.args[1].registers == std::vector<Register>{Register::RDX});

        // MinGW x64
        const CallAbiInfo gw_dtor = compute_call_abi(free_dtor, TargetAbi::MinGWX64);
        assert(gw_dtor.return_loc.uses_sret);
        assert(gw_dtor.args[0].role == ArgRole::SRet);
        assert(gw_dtor.args[0].registers == std::vector<Register>{Register::RCX});
        assert(gw_dtor.args[1].kind == ArgPassingKind::IndirectByPointer); // MinGW follows Itanium triviality for calls
        assert(gw_dtor.args[1].registers == std::vector<Register>{Register::RDX});
    }

    // Method `this` vs `sret` ordering and MSVC vs MinGW vs Itanium member struct return rule
    {
        auto obj = RecordDecl::create("Obj", RecordKind::Struct);
        FunctionDecl m_ret_pod;
        m_ret_pod.kind = FunctionKind::Member;
        m_ret_pod.owner = obj;
        m_ret_pod.name = "get_pod";
        m_ret_pod.return_type = Type::record(pod8);
        m_ret_pod.params = {Type::i32()};

        // Itanium: Pod8 returned in RAX, `this` in RDI, arg0 in RSI.
        const CallAbiInfo it_m = compute_call_abi(m_ret_pod, TargetAbi::ItaniumX64);
        assert(!it_m.return_loc.uses_sret);
        assert(it_m.args.size() == 2);
        assert(it_m.args[0].role == ArgRole::This);
        assert(it_m.args[0].registers == std::vector<Register>{Register::RDI});
        assert(it_m.args[1].registers == std::vector<Register>{Register::RSI});

        // MSVC: non-static member returning user-defined struct ALWAYS uses sret, `this` in RCX, `sret` in RDX, arg0 in R8.
        const CallAbiInfo ms_m = compute_call_abi(m_ret_pod, TargetAbi::MsvcX64);
        assert(ms_m.return_loc.uses_sret);
        assert(ms_m.args.size() == 3);
        assert(ms_m.args[0].role == ArgRole::This);
        assert(ms_m.args[0].registers == std::vector<Register>{Register::RCX});
        assert(ms_m.args[1].role == ArgRole::SRet);
        assert(ms_m.args[1].registers == std::vector<Register>{Register::RDX});
        assert(ms_m.args[2].role == ArgRole::Explicit);
        assert(ms_m.args[2].registers == std::vector<Register>{Register::R8});

        // MinGW: member returning small POD uses RAX, `this` in RCX, arg0 in RDX.
        const CallAbiInfo gw_m = compute_call_abi(m_ret_pod, TargetAbi::MinGWX64);
        assert(!gw_m.return_loc.uses_sret);
        assert(gw_m.args[0].role == ArgRole::This);
        assert(gw_m.args[0].registers == std::vector<Register>{Register::RCX});
        assert(gw_m.args[1].registers == std::vector<Register>{Register::RDX});

        // Itanium member returning HasDtor8: `sret` FIRST in RDI, `this` SECOND in RSI, arg0 in RDX.
        FunctionDecl m_ret_dtor = m_ret_pod;
        m_ret_dtor.return_type = Type::record(dtor8);
        const CallAbiInfo it_md = compute_call_abi(m_ret_dtor, TargetAbi::ItaniumX64);
        assert(it_md.return_loc.uses_sret);
        assert(it_md.args.size() == 3);
        assert(it_md.args[0].role == ArgRole::SRet);
        assert(it_md.args[0].registers == std::vector<Register>{Register::RDI});
        assert(it_md.args[1].role == ArgRole::This);
        assert(it_md.args[1].registers == std::vector<Register>{Register::RSI});
        assert(it_md.args[2].registers == std::vector<Register>{Register::RDX});
    }

    // SysV 16-byte mixed aggregate (INTEGER + SSE), HasCtor8 vs HasCopy8, Pod3, and stack spilling
    {
        auto pod16_mix = RecordDecl::create("Pod16Mix", RecordKind::Struct);
        pod16_mix->add_field("a", Type::i64());
        pod16_mix->add_field("b", Type::f64());

        const FunctionDecl f16 = FunctionDecl::free("f16", Type::record(pod16_mix), {Type::record(pod16_mix)});
        const CallAbiInfo it_16 = compute_call_abi(f16, TargetAbi::ItaniumX64);
        assert(!it_16.return_loc.uses_sret);
        assert(it_16.return_loc.kind == ReturnKind::DirectSplitRegisters);
        assert((it_16.return_loc.registers == std::vector<Register>{Register::RAX, Register::XMM0}));
        assert(it_16.args[0].kind == ArgPassingKind::DirectSplitRegisters);
        assert((it_16.args[0].registers == std::vector<Register>{Register::RDI, Register::XMM0}));

        const CallAbiInfo ms_16 = compute_call_abi(f16, TargetAbi::MsvcX64);
        assert(ms_16.return_loc.uses_sret);
        assert(ms_16.args[0].role == ArgRole::SRet);
        assert(ms_16.args[0].registers == std::vector<Register>{Register::RCX});
        assert(ms_16.args[1].kind == ArgPassingKind::IndirectByPointer);
        assert(ms_16.args[1].registers == std::vector<Register>{Register::RDX});

        // HasCtor8 vs HasCopy8
        const FunctionDecl f_ctor = FunctionDecl::free("f_ctor", Type::record(ctor8), {Type::record(ctor8)});
        assert(!compute_call_abi(f_ctor, TargetAbi::ItaniumX64).return_loc.uses_sret);
        assert(compute_call_abi(f_ctor, TargetAbi::MsvcX64).return_loc.uses_sret);
        assert(!compute_call_abi(f_ctor, TargetAbi::MinGWX64).return_loc.uses_sret);

        const FunctionDecl f_copy = FunctionDecl::free("f_copy", Type::record(copy8), {Type::record(copy8)});
        assert(compute_call_abi(f_copy, TargetAbi::ItaniumX64).args[0].role == ArgRole::SRet);
        assert(compute_call_abi(f_copy, TargetAbi::ItaniumX64).args[1].kind == ArgPassingKind::IndirectByPointer);
        assert(compute_call_abi(f_copy, TargetAbi::MsvcX64).args[1].kind == ArgPassingKind::IndirectByPointer);

        // Pod3 (3 bytes -> Win64 indirect/sret, SysV register)
        auto pod3 = RecordDecl::create("Pod3", RecordKind::Struct);
        pod3->add_field("a", Type::char_t());
        pod3->add_field("b", Type::char_t());
        pod3->add_field("c", Type::char_t());
        const FunctionDecl f_pod3 = FunctionDecl::free("f_pod3", Type::record(pod3), {Type::record(pod3)});
        assert(!compute_call_abi(f_pod3, TargetAbi::ItaniumX64).return_loc.uses_sret);
        assert(compute_call_abi(f_pod3, TargetAbi::MsvcX64).return_loc.uses_sret);
        assert(compute_call_abi(f_pod3, TargetAbi::MsvcX64).args[1].kind == ArgPassingKind::IndirectByPointer);

        // Win64 positional slots + shadow space + 5th argument on stack
        const FunctionDecl f_many = FunctionDecl::free(
            "f_many",
            Type::f64(),
            {Type::i32(), Type::f64(), Type::i64(), Type::f32(), Type::i32()});
        const CallAbiInfo ms_many = compute_call_abi(f_many, TargetAbi::MsvcX64);
        assert(ms_many.shadow_space_bytes == 32);
        assert(ms_many.stack_bytes_used == 40);
        assert(ms_many.args[0].registers == std::vector<Register>{Register::RCX});
        assert(ms_many.args[1].registers == std::vector<Register>{Register::XMM1});
        assert(ms_many.args[2].registers == std::vector<Register>{Register::R8});
        assert(ms_many.args[3].registers == std::vector<Register>{Register::XMM3});
        assert(ms_many.args[4].is_on_stack);
        assert(ms_many.args[4].stack_offset == 32);

        // SysV independent GP/XMM allocation for the same signature
        const CallAbiInfo it_many = compute_call_abi(f_many, TargetAbi::ItaniumX64);
        assert(it_many.stack_bytes_used == 0);
        assert(it_many.args[0].registers == std::vector<Register>{Register::RDI});
        assert(it_many.args[1].registers == std::vector<Register>{Register::XMM0});
        assert(it_many.args[2].registers == std::vector<Register>{Register::RSI});
        assert(it_many.args[3].registers == std::vector<Register>{Register::XMM1});
        assert(it_many.args[4].registers == std::vector<Register>{Register::RDX});
    }

    pass("test_calling_conventions_and_sret");
}

void test_abi_context_facade_and_cycles() {
    auto node = RecordDecl::create("Node", RecordKind::Struct, make_namespaces({"graph"}));
    node->add_field("value", Type::i64());
    node->add_field("next", Type::pointer(Type::record(node)));

    MethodDecl foo_sig{
        "compute",
        FunctionKind::Member,
        Type::i32(),
        {Type::i32(), Type::lvalue_ref(Type::const_(Type::record(node)))},
        CvQualifiers{true, false},
        RefQualifier::None,
        AccessSpecifier::Public,
        /*is_virtual=*/true};
    node->add_method(foo_sig);

    for (TargetAbi target : {TargetAbi::ItaniumX64, TargetAbi::MsvcX64, TargetAbi::MinGWX64}) {
        AbiContext abi(target);
        const ClassLayout layout = abi.layout_class(*node);
        assert(layout.has_vptr);
        assert(layout.vptr_offset == 0);
        assert(layout.fields[0].offset == 8);
        assert(layout.fields[1].offset == 16);
        assert(layout.size == 24);

        const LoweredVirtualCall vcall = abi.lower_virtual_call(node, foo_sig);
        assert(vcall.slot_index == 0);
        assert(vcall.vtable_byte_offset == 0);
        if (target == TargetAbi::MsvcX64) {
            assert(vcall.mangled_slot_symbol == "?compute@Node@graph@@UEBAHHAEBU12@@Z");
            assert(vcall.call_abi.args[0].registers == std::vector<Register>{Register::RCX});
        } else {
            assert(vcall.mangled_slot_symbol == "_ZNK5graph4Node7computeEiRKS0_");
            if (target == TargetAbi::ItaniumX64) {
                assert(vcall.call_abi.args[0].registers == std::vector<Register>{Register::RDI});
            } else {
                assert(vcall.call_abi.args[0].registers == std::vector<Register>{Register::RCX});
            }
        }
    }

    pass("test_abi_context_facade_and_cycles");
}

void test_templates_and_operators_itanium() {
    ItaniumMangler m(DataModel::LP64);

    // ns::Vec<int, 4>
    auto vec = RecordDecl::create_template(
        "Vec",
        {TemplateArg::type_arg(Type::i32()), TemplateArg::int_arg(4)},
        RecordKind::Struct,
        make_namespaces({"ns"}));
    vec->add_field("data", Type::array(Type::i32(), 4));

    FunctionDecl op_call = FunctionDecl::operator_fn(
        OperatorKind::Call, Type::i32(), {Type::i32()}, vec, CvQualifiers{true, false});
    assert(m.mangle_function(op_call) == "_ZNK2ns3VecIiLi4EEclEi");

    FunctionDecl op_sub = FunctionDecl::operator_fn(
        OperatorKind::Subscript, Type::lvalue_ref(Type::i32()), {Type::i32()}, vec);
    assert(m.mangle_function(op_sub) == "_ZN2ns3VecIiLi4EEixEi");

    const Type const_vec_ref = Type::lvalue_ref(Type::const_(Type::record(vec)));
    FunctionDecl op_plus = FunctionDecl::operator_fn(
        OperatorKind::Plus, Type::record(vec), {const_vec_ref}, vec, CvQualifiers{true, false});
    assert(m.mangle_function(op_plus) == "_ZNK2ns3VecIiLi4EEplERKS1_");

    FunctionDecl op_assign = FunctionDecl::operator_fn(
        OperatorKind::Assign, Type::lvalue_ref(Type::record(vec)), {const_vec_ref}, vec);
    assert(m.mangle_function(op_assign) == "_ZN2ns3VecIiLi4EEaSERKS1_");

    FunctionDecl op_bool = FunctionDecl::operator_fn(
        OperatorKind::Cast, Type::bool_t(), {}, vec, CvQualifiers{true, false});
    assert(m.mangle_function(op_bool) == "_ZNK2ns3VecIiLi4EEcvbEv");

    // Template free functions + substitutions + non-type integer & pointer args
    const FunctionDecl take_vec = FunctionDecl::template_free(
        "take_vec",
        {TemplateArg::type_arg(Type::i32()), TemplateArg::int_arg(4)},
        Type::void_t(),
        {const_vec_ref, Type::pointer(Type::record(vec))},
        make_namespaces({"ns"}));
    assert(m.mangle_function(take_vec) == "_ZN2ns8take_vecIiLi4EEEvRKNS_3VecIiLi4EEEPS2_");

    const FunctionDecl nttp_ptr = FunctionDecl::template_free(
        "nttp",
        {TemplateArg::int_arg(-5), TemplateArg::ptr_arg("g_val", Type::pointer(Type::i32()))},
        Type::i32(),
        {},
        make_namespaces({"ns"}));
    assert(m.mangle_function(nttp_ptr) == "_ZN2ns4nttpILin5EXadL_Z5g_valEEEEiv");

    const FunctionDecl nttp_null = FunctionDecl::template_free(
        "nttp",
        {TemplateArg::int_arg(0), TemplateArg::null_ptr_arg(Type::pointer(Type::i32()))},
        Type::i32(),
        {},
        make_namespaces({"ns"}));
    assert(m.mangle_function(nttp_null) == "_ZN2ns4nttpILi0ELPi0EEEiv");

    // Full operator coverage on ns::Ops
    auto ops = RecordDecl::create("Ops", RecordKind::Struct, make_namespaces({"ns"}));
    const Type ops_ref = Type::lvalue_ref(Type::const_(Type::record(ops)));
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::New, Type::pointer(Type::void_t()), {Type::usize()}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "_ZN2ns3OpsnwEm");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Delete, Type::void_t(), {Type::pointer(Type::void_t())}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "_ZN2ns3OpsdlEPv");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::NewArray, Type::pointer(Type::void_t()), {Type::usize()}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "_ZN2ns3OpsnaEm");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::DeleteArray, Type::void_t(), {Type::pointer(Type::void_t())}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "_ZN2ns3OpsdaEPv");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Eq, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpseqERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Ne, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsneERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Lt, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsltERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Le, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsleERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Gt, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsgtERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Ge, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsgeERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Minus, Type::record(ops), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsmiERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Mul, Type::record(ops), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsmlERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Div, Type::record(ops), {ops_ref}, ops, CvQualifiers{true, false})) == "_ZNK2ns3OpsdvERKS0_");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Arrow, Type::pointer(Type::record(ops)), {}, ops)) == "_ZN2ns3OpsptEv");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Deref, Type::lvalue_ref(Type::record(ops)), {}, ops)) == "_ZN2ns3OpsdeEv");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::AddrOf, Type::pointer(Type::record(ops)), {}, ops)) == "_ZN2ns3OpsadEv");

    pass("test_templates_and_operators_itanium");
}

void test_templates_and_operators_msvc() {
    MsvcMangler m;

    auto vec = RecordDecl::create_template(
        "Vec",
        {TemplateArg::type_arg(Type::i32()), TemplateArg::int_arg(4)},
        RecordKind::Struct,
        make_namespaces({"ns"}));
    vec->add_field("data", Type::array(Type::i32(), 4));

    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Call, Type::i32(), {Type::i32()}, vec, CvQualifiers{true, false})) ==
           "??R?$Vec@H$03@ns@@QEBAHH@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Subscript, Type::lvalue_ref(Type::i32()), {Type::i32()}, vec)) ==
           "??A?$Vec@H$03@ns@@QEAAAEAHH@Z");

    const Type const_vec_ref = Type::lvalue_ref(Type::const_(Type::record(vec)));
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Plus, Type::record(vec), {const_vec_ref}, vec, CvQualifiers{true, false})) ==
           "??H?$Vec@H$03@ns@@QEBA?AU01@AEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Assign, Type::lvalue_ref(Type::record(vec)), {const_vec_ref}, vec)) ==
           "??4?$Vec@H$03@ns@@QEAAAEAU01@AEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Cast, Type::bool_t(), {}, vec, CvQualifiers{true, false})) ==
           "??B?$Vec@H$03@ns@@QEBA_NXZ");

    assert(m.mangle_function(FunctionDecl::template_free(
               "id", {TemplateArg::type_arg(Type::i32())}, Type::i32(), {Type::i32()}, make_namespaces({"ns"}))) ==
           "??$id@H@ns@@YAHH@Z");
    assert(m.mangle_function(FunctionDecl::template_free(
               "id",
               {TemplateArg::type_arg(Type::record(vec))},
               Type::record(vec),
               {Type::record(vec)},
               make_namespaces({"ns"}))) ==
           "??$id@U?$Vec@H$03@ns@@@ns@@YA?AU?$Vec@H$03@0@U10@@Z");
    assert(m.mangle_function(FunctionDecl::template_free(
               "take_vec",
               {TemplateArg::type_arg(Type::i32()), TemplateArg::int_arg(4)},
               Type::void_t(),
               {const_vec_ref, Type::pointer(Type::record(vec))},
               make_namespaces({"ns"}))) ==
           "??$take_vec@H$03@ns@@YAXAEBU?$Vec@H$03@0@PEAU10@@Z");

    assert(m.mangle_function(FunctionDecl::template_free(
               "nttp",
               {TemplateArg::int_arg(-5), TemplateArg::ptr_arg("g_val", Type::pointer(Type::i32()))},
               Type::i32(),
               {},
               make_namespaces({"ns"}))) ==
           "??$nttp@$0?4$1?g_val@@3HA@ns@@YAHXZ");
    assert(m.mangle_function(FunctionDecl::template_free(
               "nttp",
               {TemplateArg::int_arg(0), TemplateArg::null_ptr_arg(Type::pointer(Type::i32()))},
               Type::i32(),
               {},
               make_namespaces({"ns"}))) ==
           "??$nttp@$0A@$0A@@ns@@YAHXZ");
    assert(m.mangle_function(FunctionDecl::template_free(
               "tfn", {TemplateArg::int_arg(-1)}, Type::i32(), {})) == "??$tfn@$0?0@@YAHXZ");
    assert(m.mangle_function(FunctionDecl::template_free(
               "tfn", {TemplateArg::int_arg(-16)}, Type::i32(), {})) == "??$tfn@$0?BA@@@YAHXZ");
    assert(m.mangle_function(FunctionDecl::template_free(
               "tfn", {TemplateArg::int_arg(16)}, Type::i32(), {})) == "??$tfn@$0BA@@@YAHXZ");

    auto ops = RecordDecl::create("Ops", RecordKind::Struct, make_namespaces({"ns"}));
    const Type ops_ref = Type::lvalue_ref(Type::const_(Type::record(ops)));
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::New, Type::pointer(Type::void_t()), {Type::usize()}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "??2Ops@ns@@SAPEAX_K@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Delete, Type::void_t(), {Type::pointer(Type::void_t())}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "??3Ops@ns@@SAXPEAX@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::NewArray, Type::pointer(Type::void_t()), {Type::usize()}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "??_UOps@ns@@SAPEAX_K@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::DeleteArray, Type::void_t(), {Type::pointer(Type::void_t())}, ops, {}, AccessSpecifier::Public, false, true)) ==
           "??_VOps@ns@@SAXPEAX@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Eq, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??8Ops@ns@@QEBA_NAEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Ne, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??9Ops@ns@@QEBA_NAEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Lt, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??MOps@ns@@QEBA_NAEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Le, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??NOps@ns@@QEBA_NAEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Gt, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??OOps@ns@@QEBA_NAEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Ge, Type::bool_t(), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??POps@ns@@QEBA_NAEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Minus, Type::record(ops), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??GOps@ns@@QEBA?AU01@AEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Mul, Type::record(ops), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??DOps@ns@@QEBA?AU01@AEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Div, Type::record(ops), {ops_ref}, ops, CvQualifiers{true, false})) ==
           "??KOps@ns@@QEBA?AU01@AEBU01@@Z");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Arrow, Type::pointer(Type::record(ops)), {}, ops)) ==
           "??COps@ns@@QEAAPEAU01@XZ");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::Deref, Type::lvalue_ref(Type::record(ops)), {}, ops)) ==
           "??DOps@ns@@QEAAAEAU01@XZ");
    assert(m.mangle_function(FunctionDecl::operator_fn(
               OperatorKind::AddrOf, Type::pointer(Type::record(ops)), {}, ops)) ==
           "??IOps@ns@@QEAAPEAU01@XZ");

    pass("test_templates_and_operators_msvc");
}

void test_multiple_and_diamond_inheritance() {
    // 1. Non-virtual multiple inheritance: MI : A, B
    auto a = RecordDecl::create("A", RecordKind::Struct);
    a->add_field("a", Type::i32());
    a->add_method(MethodDecl{"~A", FunctionKind::Destructor, Type::void_t(), {}, {}, RefQualifier::None, AccessSpecifier::Public, true});
    a->add_method(MethodDecl{"fa", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true});

    auto b = RecordDecl::create("B", RecordKind::Struct);
    b->add_field("b", Type::i32());
    b->add_method(MethodDecl{"~B", FunctionKind::Destructor, Type::void_t(), {}, {}, RefQualifier::None, AccessSpecifier::Public, true});
    b->add_method(MethodDecl{"fb", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true});

    auto mi = RecordDecl::create("MI", RecordKind::Struct);
    mi->add_base(a);
    mi->add_base(b);
    mi->add_field("c", Type::i32());
    mi->add_method(MethodDecl{"~MI", FunctionKind::Destructor, Type::void_t(), {}, {}, RefQualifier::None, AccessSpecifier::Public, true, true});
    mi->add_method(MethodDecl{"fa", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true, true});
    mi->add_method(MethodDecl{"fb", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true, true});
    mi->add_method(MethodDecl{"fmi", FunctionKind::Member, Type::i32(), {}, {}, RefQualifier::None, AccessSpecifier::Public, true});

    {
        AbiContext abi_it(TargetAbi::ItaniumX64);
        const ClassLayout lay = abi_it.layout_class(*mi);
        assert(lay.size == 32);
        assert(lay.alignment == 8);
        assert(lay.base_layouts.size() == 2);
        assert(lay.base_layouts[0].base_name == "A" && lay.base_layouts[0].offset == 0 && lay.base_layouts[0].is_primary);
        assert(lay.base_layouts[1].base_name == "B" && lay.base_layouts[1].offset == 16 && !lay.base_layouts[1].is_primary);
        assert(lay.fields[0].offset == 28);
        assert(lay.vtable.slots.size() == 5);
        assert(lay.vtable.slots[4].mangled_symbol == "_ZN2MI3fmiEv");
        assert(lay.secondary_vtables.size() == 1);
        assert(lay.secondary_vtables[0].base_name == "B");
        assert(lay.secondary_vtables[0].base_offset == 16);
        assert(lay.secondary_vtables[0].offset_to_top == -16);
        assert(lay.secondary_vtables[0].vtable.slots[0].this_adjustment == -16);
        assert(lay.secondary_vtables[0].vtable.slots[0].thunk_symbol == "_ZThn16_N2MID1Ev");
        assert(lay.secondary_vtables[0].vtable.slots[1].thunk_symbol == "_ZThn16_N2MID0Ev");
        assert(lay.secondary_vtables[0].vtable.slots[2].thunk_symbol == "_ZThn16_NK2MI2fbEv");

        const auto thunks = abi_it.collect_thunks(*mi);
        assert(thunks.size() == 3);
        assert(thunks[2].this_adjustment == -16);
        assert(thunks[2].target_symbol == "_ZNK2MI2fbEv");
        assert(thunks[2].thunk_symbol == "_ZThn16_NK2MI2fbEv");
    }

    {
        AbiContext abi_ms(TargetAbi::MsvcX64);
        const ClassLayout lay = abi_ms.layout_class(*mi);
        assert(lay.size == 40);
        assert(lay.fields[0].offset == 32);
        assert(lay.vtable.vtable_symbol == "??_7MI@@6BA@@@");
        assert(lay.secondary_vtables.size() == 1);
        assert(lay.secondary_vtables[0].vtable.vtable_symbol == "??_7MI@@6BB@@@");
        assert(lay.secondary_vtables[0].vtable.rtti_symbol == "??_R4MI@@6BB@@@");
        assert(lay.secondary_vtables[0].vtable.slots[0].this_adjustment == -16);
        assert(lay.secondary_vtables[0].vtable.slots[0].thunk_symbol == "??_GMI@@WBA@EAAPEAXI@Z");
    }

    // 2. Diamond virtual inheritance: Diamond : Left, Right; Left/Right : virtual VBase
    auto vbase = RecordDecl::create("VBase", RecordKind::Struct);
    vbase->add_field("v", Type::i32());
    vbase->add_method(MethodDecl{"~VBase", FunctionKind::Destructor, Type::void_t(), {}, {}, RefQualifier::None, AccessSpecifier::Public, true});
    vbase->add_method(MethodDecl{"fv", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true});

    auto left = RecordDecl::create("Left", RecordKind::Struct);
    left->add_base(vbase, /*is_virtual=*/true);
    left->add_field("l", Type::i32());
    left->add_method(MethodDecl{"fl", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true});

    auto right = RecordDecl::create("Right", RecordKind::Struct);
    right->add_base(vbase, /*is_virtual=*/true);
    right->add_field("r", Type::i32());
    right->add_method(MethodDecl{"fv", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true, true});

    auto diamond = RecordDecl::create("Diamond", RecordKind::Struct);
    diamond->add_base(left);
    diamond->add_base(right);
    diamond->add_field("d", Type::i32());
    diamond->add_method(MethodDecl{"~Diamond", FunctionKind::Destructor, Type::void_t(), {}, {}, RefQualifier::None, AccessSpecifier::Public, true, true});
    diamond->add_method(MethodDecl{"fv", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true, true});

    {
        AbiContext abi_it(TargetAbi::ItaniumX64);
        const ClassLayout dm = abi_it.layout_class(*diamond);
        assert(dm.size == 48);
        assert(dm.data_size == 44);
        assert(dm.non_virtual_size == 32);
        assert(dm.base_layouts.size() == 3);
        assert(dm.base_layouts[0].base_name == "Left" && dm.base_layouts[0].offset == 0);
        assert(dm.base_layouts[1].base_name == "Right" && dm.base_layouts[1].offset == 16);
        assert(dm.fields[0].offset == 28);
        assert(dm.base_layouts[2].base_name == "VBase" && dm.base_layouts[2].offset == 32 && dm.base_layouts[2].is_virtual);
        assert((dm.vtable.vbase_offsets == std::vector<std::int64_t>{32}));
        assert(dm.secondary_vtables.size() == 2);
        assert(dm.secondary_vtables[0].base_name == "Right");
        assert(dm.secondary_vtables[0].offset_to_top == -16);
        assert((dm.secondary_vtables[0].vbase_offsets == std::vector<std::int64_t>{16}));
        assert(dm.secondary_vtables[1].base_name == "VBase");
        assert(dm.secondary_vtables[1].is_virtual_base);
        assert(dm.secondary_vtables[1].offset_to_top == -32);
        assert((dm.secondary_vtables[1].vcall_offsets == std::vector<std::int64_t>{-32, -32}));
        assert(dm.secondary_vtables[1].vtable.slots[0].vcall_offset == -24);
        assert(dm.secondary_vtables[1].vtable.slots[0].thunk_symbol == "_ZTv0_n24_N7DiamondD1Ev");
        assert(dm.secondary_vtables[1].vtable.slots[1].thunk_symbol == "_ZTv0_n24_N7DiamondD0Ev");
        assert(dm.secondary_vtables[1].vtable.slots[2].vcall_offset == -32);
        assert(dm.secondary_vtables[1].vtable.slots[2].thunk_symbol == "_ZTv0_n32_NK7Diamond2fvEv");
    }

    {
        AbiContext abi_ms(TargetAbi::MsvcX64);
        const ClassLayout dm = abi_ms.layout_class(*diamond);
        assert(dm.size == 72);
        assert(dm.non_virtual_size == 48);
        assert(dm.base_layouts.size() == 3);
        assert(dm.base_layouts[0].base_name == "Left" && dm.base_layouts[0].offset == 0);
        assert(dm.base_layouts[1].base_name == "Right" && dm.base_layouts[1].offset == 24);
        assert(dm.fields[0].offset == 40);
        assert(dm.base_layouts[2].base_name == "VBase" && dm.base_layouts[2].offset == 56);
        assert(dm.base_layouts[2].vtordisp_offset == 52);
        assert(dm.vbtables.size() == 2);
        assert(dm.vbtables[0].vbtable_symbol == "??_8Diamond@@7BLeft@@@");
        assert(dm.vbtables[0].vbptr_offset_in_object == 8);
        assert(dm.vbtables[0].entries[0].offset_from_vbptr == -8);
        assert(dm.vbtables[0].entries[1].offset_from_vbptr == 48);
        assert(dm.vbtables[1].vbtable_symbol == "??_8Diamond@@7BRight@@@");
        assert(dm.vbtables[1].vbptr_offset_in_object == 24);
        assert(dm.vbtables[1].entries[0].offset_from_vbptr == 0);
        assert(dm.vbtables[1].entries[1].offset_from_vbptr == 32);
        assert(dm.secondary_vtables.size() == 1);
        assert(dm.secondary_vtables[0].vtable.vtable_symbol == "??_7Diamond@@6BVBase@@@");
        assert(dm.secondary_vtables[0].vtable.slots[0].vtordisp_offset == -4);
        assert(dm.secondary_vtables[0].vtable.slots[0].thunk_symbol == "??_GDiamond@@$4PPPPPPPM@A@EAAPEAXI@Z");
        assert(dm.secondary_vtables[0].vtable.slots[1].thunk_symbol == "?fv@Diamond@@$4PPPPPPPM@A@EBAHXZ");
    }

    pass("test_multiple_and_diamond_inheritance");
}

void test_rtti_and_exceptions_metadata() {
    auto a = RecordDecl::create("A", RecordKind::Struct);
    a->add_field("a", Type::i32());
    a->add_method(MethodDecl{"fa", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true});
    auto b = RecordDecl::create("B", RecordKind::Struct);
    b->add_field("b", Type::i32());
    b->add_method(MethodDecl{"fb", FunctionKind::Member, Type::i32(), {}, CvQualifiers{true, false}, RefQualifier::None, AccessSpecifier::Public, true});

    auto single_der = RecordDecl::create("SingleDer", RecordKind::Struct);
    single_der->add_base(a);

    auto mi = RecordDecl::create("MI", RecordKind::Struct);
    mi->add_base(a);
    mi->add_base(b);

    auto vbase = RecordDecl::create("VBase", RecordKind::Struct);
    auto left = RecordDecl::create("Left", RecordKind::Struct);
    left->add_base(vbase, /*is_virtual=*/true);
    left->add_field("l", Type::i32());
    auto right = RecordDecl::create("Right", RecordKind::Struct);
    right->add_base(vbase, /*is_virtual=*/true);
    right->add_field("r", Type::i32());
    auto diamond = RecordDecl::create("Diamond", RecordKind::Struct);
    diamond->add_base(left);
    diamond->add_base(right);

    // Itanium RTTI & exception type_info layouts
    {
        AbiContext abi(TargetAbi::ItaniumX64);
        const RttiLayout r_a = abi.rtti_layout(*a);
        assert(r_a.itanium_kind == ItaniumRttiKind::ClassTypeInfo);
        assert(r_a.rtti_symbol == "_ZTI1A");
        assert(r_a.name_symbol == "_ZTS1A");
        assert(r_a.name_string == "1A");
        assert(r_a.typeinfo_vtable_symbol == "_ZTVN10__cxxabiv117__class_type_infoE");
        assert(r_a.size == 16);

        const RttiLayout r_si = abi.rtti_layout(*single_der);
        assert(r_si.itanium_kind == ItaniumRttiKind::SiClassTypeInfo);
        assert(r_si.single_base_rtti_symbol == "_ZTI1A");
        assert(r_si.typeinfo_vtable_symbol == "_ZTVN10__cxxabiv120__si_class_type_infoE");
        assert(r_si.size == 24);

        const RttiLayout r_mi = abi.rtti_layout(*mi);
        assert(r_mi.itanium_kind == ItaniumRttiKind::VmiClassTypeInfo);
        assert(r_mi.vmi_flags == 0);
        assert(r_mi.vmi_bases.size() == 2);
        assert(r_mi.vmi_bases[0].offset_flags == 2);
        assert(r_mi.vmi_bases[1].offset_flags == 4098);
        assert(r_mi.size == 56);

        const RttiLayout r_left = abi.rtti_layout(*left);
        assert(r_left.itanium_kind == ItaniumRttiKind::VmiClassTypeInfo);
        assert(r_left.vmi_bases.size() == 1);
        assert(r_left.vmi_bases[0].is_virtual);
        assert(r_left.vmi_bases[0].offset_flags == -6141);

        const RttiLayout r_dm = abi.rtti_layout(*diamond);
        assert(r_dm.itanium_kind == ItaniumRttiKind::VmiClassTypeInfo);
        assert(r_dm.vmi_flags == 2);
        assert(r_dm.vmi_bases[0].offset_flags == 2);
        assert(r_dm.vmi_bases[1].offset_flags == 4098);

        // Exception catch/throw types: int and const A*
        const RttiLayout r_int = abi.rtti_layout(Type::i32());
        assert(r_int.rtti_symbol == "_ZTIi");
        assert(r_int.name_symbol == "_ZTSi");
        const RttiLayout r_cptr = abi.rtti_layout(Type::pointer(Type::const_(Type::record(a))));
        assert(r_cptr.rtti_symbol == "_ZTIPK1A");
        assert(r_cptr.name_symbol == "_ZTSPK1A");
        assert(r_cptr.itanium_kind == ItaniumRttiKind::Pointer);
    }

    // MSVC RTTI TypeDescriptor & CompleteObjectLocator
    {
        AbiContext abi(TargetAbi::MsvcX64);
        const RttiLayout r_a = abi.rtti_layout(*a);
        assert(r_a.rtti_symbol == "??_R0?AUA@@@8");
        assert(r_a.name_string == ".?AUA@@");
        assert(r_a.typeinfo_vtable_symbol == "??_7type_info@@6B@");
        assert(r_a.size == 24); // align_up(16 + 7 + 1, 8)
        assert(r_a.msvc_base_array_symbol == "??_R2A@@8");
        assert(r_a.msvc_hierarchy_symbol == "??_R3A@@8");
        assert(r_a.msvc_locator_symbol == "??_R4A@@6B@");
        assert(r_a.msvc_locator_size == 24);

        const RttiLayout r_int = abi.rtti_layout(Type::i32());
        assert(r_int.rtti_symbol == "??_R0H@8");
        assert(r_int.name_string == ".H");
        assert(r_int.size == 24);

        const RttiLayout r_aptr = abi.rtti_layout(Type::pointer(Type::record(a)));
        assert(r_aptr.rtti_symbol == "??_R0PEAUA@@@8");
        assert(r_aptr.name_string == ".PEAUA@@");
    }

    pass("test_rtti_and_exceptions_metadata");
}

} // namespace

int main() {
    std::cout << "Running cppabi-kit test suite...\n";
    test_itanium_primitives_and_free_functions();
    test_itanium_substitutions_and_namespaces();
    test_itanium_methods_ctors_dtors();
    test_msvc_mangler();
    test_class_layout_and_vtable();
    test_calling_conventions_and_sret();
    test_abi_context_facade_and_cycles();
    test_templates_and_operators_itanium();
    test_templates_and_operators_msvc();
    test_multiple_and_diamond_inheritance();
    test_rtti_and_exceptions_metadata();
    std::cout << "All " << g_tests_passed << " test groups passed!\n";
    return 0;
}
