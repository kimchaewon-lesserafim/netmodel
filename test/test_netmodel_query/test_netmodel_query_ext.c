/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2022 SoftAtHome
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

#include "test_netmodel_query_ext.h"
#include "test_utility.h"

static amxd_dm_t dm;
static amxo_parser_t parser;
static const char* odl_defs = "../../odl/netmodel_definition.odl";

static const int nr_of_intfs = 3;

int test_query_ext_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;
    int retval = 0;
    amxd_trans_t trans;
    int i = 0;
    char name[64];
    intf_t* intf_0 = NULL;
    intf_t* intf_1 = NULL;
    intf_t* intf_2 = NULL;

    assert_int_equal(amxd_trans_init(&trans), 0);

    test_init_dm(&dm, &parser);
    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    retval = amxo_parser_parse_file(&parser, odl_defs, root_obj);
    assert_int_equal(retval, 0);
    assert_int_equal(amxo_parser_scan_mib_dir(&parser, "./"), 0);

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

    intf_0 = intf_find("intf_0");
    intf_1 = intf_find("intf_1");
    intf_2 = intf_find("intf_2");
    intf_link(intf_0, intf_1);
    intf_link(intf_1, intf_2);
    handle_events();

    amxd_trans_clean(&trans);
    return 0;
}

int test_query_ext_teardown(UNUSED void** state) {
    assert_int_equal(_nm_main(1, &dm, &parser), 0);
    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);

    return 0;
}

static amxd_status_t invoke_query_func_ext(amxd_object_t* intf_obj,
                                           const char* func,
                                           const char* flag,
                                           const char* condition,
                                           const char* traverse,
                                           const char* subscriber,
                                           const char* cl,
                                           const char* ac,
                                           const char* ac_traverse,
                                           amxc_var_t* ret) {
    amxc_var_t args;
    amxc_var_init(&args);
    amxd_status_t status = amxd_status_unknown_error;

    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "flag", flag);
    amxc_var_add_key(cstring_t, &args, "condition", condition);
    amxc_var_add_key(cstring_t, &args, "traverse", traverse);
    amxc_var_add_key(cstring_t, &args, "subscriber", subscriber);
    amxc_var_add_key(cstring_t, &args, "class", cl);
    amxc_var_add_key(cstring_t, &args, "active_condition", ac);
    amxc_var_add_key(cstring_t, &args, "ac_traverse", ac_traverse);
    status = invoke_dm_func(intf_obj, func, &args, ret);

    amxc_var_clean(&args);

    return status;
}

static void test_flag_op(amxd_object_t* obj, const char* flag, bool add) {
    intf_t* intf = (intf_t*) obj->priv;
    amxc_set_t set;
    amxd_trans_t trans;
    char* flag_str = NULL;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxc_set_init(&set, false);
    amxc_set_parse(&set, flag);

    assert_non_null(intf);
    assert_non_null(intf_flagset(intf));

    // Update flagset
    if(add) {
        amxc_set_union(intf_flagset(intf), &set);
    } else {
        amxc_set_subtract(intf_flagset(intf), &set);
    }
    flag_str = amxc_set_to_string(intf_flagset(intf));

    // Update dm
    amxd_trans_select_object(&trans, obj);
    amxd_trans_set_value(cstring_t, &trans, "Flags", flag_str);
    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    free(flag_str);
    amxd_trans_clean(&trans);
    amxc_set_clean(&set);
}

static void test_set_flag(amxd_object_t* intf, const char* flag) {
    test_flag_op(intf, flag, true);
}

static void test_clear_flag(amxd_object_t* intf, const char* flag) {
    test_flag_op(intf, flag, false);
}

static bool check_query(amxc_var_t* ret, amxc_var_t* value) {
    bool status = false;
    query_t* q = NULL;
    int rv = -1;

    when_false(amxc_var_type_of(ret) == AMXC_VAR_ID_UINT32, exit);
    when_false(GET_UINT32(ret, NULL) != 0, exit);

    // Find query structure
    q = query_find(GET_UINT32(ret, NULL));
    // Compare result with given value
    when_false(amxc_var_compare(query_result(q), value, &rv) == 0, exit);
    when_false(rv == 0, exit);

    status = true;

exit:
    return status;
}

void test_query_ext_empty_ac(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.1.");
    amxc_var_t var;
    amxc_var_t ret;
    amxc_var_t value;

    assert_non_null(intf_obj);
    amxc_var_init(&var);
    amxc_var_init(&ret);
    amxc_var_init(&value);

    // Open query
    assert_int_equal(invoke_query_func_ext(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", NULL, NULL, &ret), 0);
    // Check the query
    amxc_var_set(bool, &value, false);
    assert_true(check_query(&ret, &value));

    amxc_var_clean(&var);
    amxc_var_clean(&ret);
}

void test_query_ext_ac_this(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.1.");
    amxc_var_t var;
    amxc_var_t ret;
    amxc_var_t value;

    assert_non_null(intf_obj);
    amxc_var_init(&var);
    amxc_var_init(&ret);
    amxc_var_init(&value);

    // Open query
    assert_int_equal(invoke_query_func_ext(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", "!blocked", "this", &ret), 0);
    // Check the query, should be open and the value should be false
    amxc_var_set(bool, &value, false);
    assert_true(check_query(&ret, &value));

    // Add the blocked flag to this interface
    test_set_flag(intf_obj, "blocked");
    // Check the query, should be NULL
    assert_true(check_query(&ret, NULL));

    // Set the red flag
    test_set_flag(intf_obj, "red");
    // Should still be NULL
    assert_true(check_query(&ret, NULL));

    // Remove the blocked flag
    test_clear_flag(intf_obj, "blocked");
    // The query should return true now
    amxc_var_set(bool, &value, true);
    assert_true(check_query(&ret, &value));

    amxc_var_clean(&var);
    amxc_var_clean(&ret);
}

void test_query_ext_ac_down(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.1.");
    amxd_object_t* intf_obj_2 = amxd_dm_findf(&dm, "NetModel.Intf.2.");
    amxc_var_t var;
    amxc_var_t ret;
    amxc_var_t value;

    assert_non_null(intf_obj);
    assert_non_null(intf_obj_2);
    amxc_var_init(&var);
    amxc_var_init(&ret);
    amxc_var_init(&value);

    // Open query
    assert_int_equal(invoke_query_func_ext(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", "!blocked", "down", &ret), 0);
    // Check the query, should be open and the value should be false
    amxc_var_set(bool, &value, false);
    assert_true(check_query(&ret, &value));

    // Add the blocked flag to the interface below the one where the query was opened
    test_set_flag(intf_obj_2, "blocked");
    // Check the query, should be NULL
    assert_true(check_query(&ret, NULL));

    // Set the red flag
    test_set_flag(intf_obj, "red");
    // Should still be NULL
    assert_true(check_query(&ret, NULL));

    // Remove the blocked flag
    test_clear_flag(intf_obj_2, "blocked");
    // The query should return true now
    amxc_var_set(bool, &value, true);
    assert_true(check_query(&ret, &value));

    amxc_var_clean(&var);
    amxc_var_clean(&ret);
}

void test_query_ext_ac_up(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.3.");
    amxd_object_t* intf_obj_2 = amxd_dm_findf(&dm, "NetModel.Intf.2.");
    amxc_var_t var;
    amxc_var_t ret;
    amxc_var_t value;

    assert_non_null(intf_obj);
    assert_non_null(intf_obj_2);
    amxc_var_init(&var);
    amxc_var_init(&ret);
    amxc_var_init(&value);

    // Open query
    assert_int_equal(invoke_query_func_ext(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", "blocked", "up", &ret), 0);
    // Check the query, should be open and the value should be NULL
    assert_true(check_query(&ret, NULL));

    // Add the blocked flag to the interface below the one where the query was opened
    test_set_flag(intf_obj_2, "blocked");
    // Check the query, should be false
    amxc_var_set(bool, &value, false);
    assert_true(check_query(&ret, &value));

    // Set the red flag
    test_set_flag(intf_obj, "red");
    // The query should return true now
    amxc_var_set(bool, &value, true);
    assert_true(check_query(&ret, &value));

    // Remove the blocked flag
    test_clear_flag(intf_obj_2, "blocked");
    // Should be a NULL variant again
    assert_true(check_query(&ret, NULL));

    amxc_var_clean(&var);
    amxc_var_clean(&ret);
}

void test_query_ext_duplicate(UNUSED void** state) {
    amxd_object_t* intf_obj = amxd_dm_findf(&dm, "NetModel.Intf.1.");
    amxc_var_t var;
    amxc_var_t ret;
    amxc_var_t value;
    uint32_t id = 0;

    assert_non_null(intf_obj);
    amxc_var_init(&var);
    amxc_var_init(&ret);
    amxc_var_init(&value);

    // Open query
    assert_int_equal(invoke_query_func_ext(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", "!blocked", "this", &ret), 0);
    // Check the query, should be open and the value should be false
    amxc_var_set(bool, &value, false);
    assert_true(check_query(&ret, &value));
    id = GET_UINT32(&ret, NULL);

    // Open the same query again
    assert_int_equal(invoke_query_func_ext(intf_obj, "openQuery", "red", "!blue", "down", "me", "hasFlag", "!blocked", "this", &ret), 0);
    // Should be the same query id
    assert_int_equal(id, GET_UINT32(&ret, NULL));

    // Close one query
    assert_int_equal(invoke_query_func_ext(intf_obj, "closeQuery", "red", "!blue", "down", "me", "hasFlag", "!blocked", "this", &ret), 0);
    // The query should still be open
    amxc_var_set(uint32_t, &ret, id);
    assert_true(check_query(&ret, &value));

    amxc_var_clean(&var);
    amxc_var_clean(&ret);
}
