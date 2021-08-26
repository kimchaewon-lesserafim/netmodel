/****************************************************************************
**
** Copyright (c) 2021 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>

#include <amxo/amxo.h>

#include "intf.h"
#include "query.h"
#include "dm_intf.h"
#include "dm_query.h"

#include "test_netmodel_query.h"

static amxd_dm_t dm;
static amxo_parser_t parser;
static const char* odl_defs = "../../odl/netmodel_definition.odl";

static const int nr_of_intfs = 1;

static void handle_events(void) {
    printf("Handling events ");
    while(amxp_signal_read() == 0) {
        printf(".");
    }
    printf("\n");
}

int test_query_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;
    int retval = 0;
    amxd_trans_t trans;
    int i = 0;
    char name[64];

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);
    assert_int_equal(amxd_trans_init(&trans), 0);

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    amxo_resolver_ftab_add(&parser, "interface_added", AMXO_FUNC(_interface_added));
    amxo_resolver_ftab_add(&parser, "interface_removed", AMXO_FUNC(_interface_removed));
    amxo_resolver_ftab_add(&parser, "ulintf_added", AMXO_FUNC(_ulintf_added));
    amxo_resolver_ftab_add(&parser, "ulintf_removed", AMXO_FUNC(_ulintf_removed));
    amxo_resolver_ftab_add(&parser, "llintf_added", AMXO_FUNC(_llintf_added));
    amxo_resolver_ftab_add(&parser, "llintf_removed", AMXO_FUNC(_llintf_removed));
    amxo_resolver_ftab_add(&parser, "linkIntfs", AMXO_FUNC(_linkIntfs));
    amxo_resolver_ftab_add(&parser, "unlinkIntfs", AMXO_FUNC(_unlinkIntfs));
    amxo_resolver_ftab_add(&parser, "scanMibDir", AMXO_FUNC(_scanMibDir));
    amxo_resolver_ftab_add(&parser, "intf_flags_changed", AMXO_FUNC(_intf_flags_changed));
    amxo_resolver_ftab_add(&parser, "setFlag", AMXO_FUNC(_setFlag));
    amxo_resolver_ftab_add(&parser, "clearFlag", AMXO_FUNC(_clearFlag));
    amxo_resolver_ftab_add(&parser, "hasFlag", AMXO_FUNC(_hasFlag));
    amxo_resolver_ftab_add(&parser, "getResult", AMXO_FUNC(_getResult));
    amxo_resolver_ftab_add(&parser, "openQuery", AMXO_FUNC(_openQuery));
    amxo_resolver_ftab_add(&parser, "closeQuery", AMXO_FUNC(_closeQuery));
    amxo_resolver_ftab_add(&parser, "query_removed", AMXO_FUNC(_query_removed));

    retval = amxo_parser_parse_file(&parser, odl_defs, root_obj);
    printf("PARSER MESSAGE = %s\n", amxc_string_get(&parser.msg, 0));
    assert_int_equal(retval, 0);

    handle_events();

    assert_int_equal(_nm_main(0, &dm, &parser), 0);

    amxd_trans_select_pathf(&trans, "NetModel.Intf.");

    for(i = 0; i < nr_of_intfs; i++) {
        snprintf(name, sizeof(name), "intf_%d", i);
        amxd_trans_add_inst(&trans, 0, name);
        amxd_trans_select_pathf(&trans, ".^");
    }

    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    amxd_trans_clean(&trans);
    return 0;
}

int test_query_teardown(UNUSED void** state) {
    assert_int_equal(_nm_main(1, &dm, &parser), 0);
    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);

    return 0;
}

#if 0
static amxd_status_t invoke_flag_func(amxd_object_t* intf_obj,
                                      const char* func,
                                      const char* flag,
                                      const char* condition,
                                      const char* traverse,
                                      amxc_var_t* ret) {
    amxc_var_t args;
    amxc_var_init(&args);
    amxd_status_t status = amxd_status_unknown_error;

    amxc_var_clean(ret);

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "flag", flag);
    amxc_var_add_key(cstring_t, &args, "condition", condition);
    amxc_var_add_key(cstring_t, &args, "traverse", traverse);
    status = amxd_object_invoke_function(intf_obj, func, &args, ret);
    handle_events();

    amxc_var_clean(&args);

    return status;
}
#endif

static amxd_status_t invoke_dm_func(amxd_object_t* intf_obj,
                                    const char* func,
                                    const char* flag,
                                    const char* condition,
                                    const char* traverse,
                                    const char* subscriber,
                                    const char* cl,
                                    amxc_var_t* ret) {
    amxc_var_t args;
    amxc_var_init(&args);
    amxd_status_t status = amxd_status_unknown_error;

    amxc_var_clean(ret);

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "flag", flag);
    amxc_var_add_key(cstring_t, &args, "condition", condition);
    amxc_var_add_key(cstring_t, &args, "traverse", traverse);
    amxc_var_add_key(cstring_t, &args, "subscriber", subscriber);
    amxc_var_add_key(cstring_t, &args, "class", cl);
    status = amxd_object_invoke_function(intf_obj, func, &args, ret);
    handle_events();

    amxc_var_clean(&args);

    return status;
}

static void check_query_open(amxc_var_t* ret, amxd_object_t* intf) {
    assert_true(amxc_var_type_of(ret) == AMXC_VAR_ID_UINT32);
    assert_int_not_equal(amxc_var_constcast(uint32_t, ret), 0);
    assert_non_null(amxd_object_findf(intf, "Query.%d.", amxc_var_constcast(uint32_t, ret)));
}

void test_query_open(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.intf_0");
    amxc_var_t ret;
    amxc_var_t ret_cmp;

    assert_non_null(intf_obj);
    amxc_var_init(&ret);
    amxc_var_init(&ret_cmp);

    // Open query
    assert_int_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", &ret), 0);
    check_query_open(&ret, intf_obj);

    // Opening the same query multiple times should return the same id
    assert_int_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", &ret_cmp), 0);
    check_query_open(&ret_cmp, intf_obj);
    assert_int_equal(amxc_var_constcast(uint32_t, &ret), amxc_var_constcast(uint32_t, &ret_cmp));

    // Not all params are mandatory
    assert_int_equal(invoke_dm_func(intf_obj, "openQuery", "red", NULL, NULL, "me", "hasFlag", &ret), 0);
    check_query_open(&ret, intf_obj);

    // Nonexistent class
    assert_int_not_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", "me", "nope", &ret), 0);

    // Missing mandatory params
    assert_int_not_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", NULL, "hasFlag", &ret), 0);
    assert_int_not_equal(invoke_dm_func(intf_obj, "openQuery", NULL, "!blue", "down", "me", "hasFlag", &ret), 0);
    assert_int_not_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", "me", NULL, &ret), 0);
}

void test_query_close(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.intf_0");
    amxc_var_t ret;
    uint32_t id = 0;

    assert_non_null(intf_obj);
    amxc_var_init(&ret);

    // Open query
    assert_int_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", &ret), 0);
    check_query_open(&ret, intf_obj);
    id = amxc_var_constcast(uint32_t, &ret);

    // Close query
    assert_int_equal(invoke_dm_func(intf_obj, "closeQuery", "red", "!blue", "down", "me", "hasFlag", &ret), 0);
    assert_null(amxd_object_findf(intf_obj, "Query.%d.", id));

    // Queries must be closed as many times as they are opened to be completely removed
    for(unsigned int i = 0; i < 10; i++) {
        assert_int_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", &ret), 0);
        check_query_open(&ret, intf_obj);
        id = amxc_var_constcast(uint32_t, &ret);
    }

    for(unsigned int i = 0; i < 9; i++) {
        assert_int_equal(invoke_dm_func(intf_obj, "closeQuery", "red", "!blue", "down", "me", "hasFlag", &ret), 0);
        assert_non_null(amxd_object_findf(intf_obj, "Query.%d.", id));
    }
    assert_int_equal(invoke_dm_func(intf_obj, "closeQuery", "red", "!blue", "down", "me", "hasFlag", &ret), 0);
    assert_null(amxd_object_findf(intf_obj, "Query.%d.", id));

    // Close nonexisting query
    assert_int_not_equal(invoke_dm_func(intf_obj, "closeQuery", "nope", "!blue", "down", "me", "hasFlag", &ret), 0);
}

void test_query_trigger(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.intf_0");
    amxd_object_t* query_obj = NULL;
    amxc_var_t ret;
    uint32_t id = 0;

    assert_non_null(intf_obj);
    amxc_var_init(&ret);

    // Open query
    assert_int_equal(invoke_dm_func(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", &ret), 0);
    check_query_open(&ret, intf_obj);
    id = amxc_var_constcast(uint32_t, &ret);
    query_obj = amxd_object_findf(intf_obj, "Query.%d.", id);

    // Get the query result, should be false
    assert_int_equal(invoke_dm_func(query_obj, "getResult", NULL, NULL, NULL, NULL, NULL, &ret), 0);
    assert_true(amxc_var_type_of(&ret) == AMXC_VAR_ID_BOOL);
    assert_false(amxc_var_constcast(bool, &ret));

    // Add the "red" flag
    assert_int_equal(invoke_dm_func(intf_obj, "setFlag", "red", "", "down", NULL, NULL, &ret), 0);

    // Get the query result, should be true now
    assert_int_equal(invoke_dm_func(query_obj, "getResult", NULL, NULL, NULL, NULL, NULL, &ret), 0);
    assert_true(amxc_var_type_of(&ret) == AMXC_VAR_ID_BOOL);
    assert_true(amxc_var_constcast(bool, &ret));
}
