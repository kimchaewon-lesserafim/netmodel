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

#include <amxb/amxb_register.h>

#include "intf.h"
#include "query.h"
#include "dm_intf.h"
#include "dm_query.h"

#include "test_netmodel_populate.h"
#include "test_utility.h"

static amxd_dm_t dm;
static amxo_parser_t parser;
static const char* nm_odl = "../../odl/netmodel_definition.odl";
static const char* odl_mock_bridging = "mock_bridging.odl";
static const char* odl_mock_bridging_populate = "mock_bridging_populate.odl";
static const char* odl_mock_dhcpv4 = "mock_dhcpv4.odl";
static const char* odl_mock_dhcpv4_populate = "mock_dhcpv4_populate.odl";
static const char* odl_mock_extra_bridge_port = "mock_extra_bridge_port.odl";
static const char* odl_mock_extra_eth_link = "mock_extra_eth_link.odl";
static const char* odl_mock_ethernet = "mock_ethernet.odl";
static const char* odl_mock_config = "mock_config.odl";
static amxd_object_t* root_obj = NULL;
static amxb_bus_ctx_t* bus_ctx = NULL;

static void send_config_to_nm(void) {
    amxc_string_t sections;
    amxc_llist_t llsections;
    amxc_var_t args;
    amxc_var_t ret;
    amxc_var_t* config = NULL;

    amxc_string_init(&sections, 0);
    amxc_llist_init(&llsections);
    amxc_var_init(&args);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_init(&ret);
    config = amxc_var_add_new_key(&args, "config");
    amxc_var_set_type(config, AMXC_VAR_ID_HTABLE);

    amxc_string_set(&sections, GETP_CHAR(&parser.config, "NetModel"));
    amxc_string_split_to_llist(&sections, &llsections, ',');
    amxc_llist_for_each(it, &llsections) {
        const char* section = amxc_string_get(amxc_string_from_llist_it(it), 0);
        amxc_var_t* tmp = NULL;
        amxc_var_t* section_var = GETP_ARG(&parser.config, section);

        if(section_var == NULL) {
            continue;
        }

        tmp = amxc_var_add_new_key(config, section);
        amxc_var_copy(tmp, section_var);
    }

    amxb_call(bus_ctx, "NetModel.", "registerSync", &args, &ret, 5);

    amxc_var_clean(&args);
    amxc_var_clean(&ret);
    amxc_string_clean(&sections);
    amxc_llist_clean(&llsections, amxc_string_list_it_free);
}

int test_populate_setup(UNUSED void** state) {

    test_init_dm(&dm, &parser);
    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    assert_int_equal(amxo_parser_parse_file(&parser, nm_odl, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_ethernet, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_bridging, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_dhcpv4, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_config, root_obj), 0);

    assert_int_equal(_nm_main(0, &dm, &parser), 0);
    handle_events();

    test_register_dummy_be();
    // Create dummy/fake bus connections
    assert_int_equal(amxb_connect(&bus_ctx, "dummy:/tmp/dummy.sock"), 0);
    assert_int_equal(amxo_connection_add(&parser, amxb_get_fd(bus_ctx), connection_read, "dummy:/tmp/dummy.sock", AMXO_BUS, bus_ctx), 0);
    // Register data model
    assert_int_equal(amxb_register(bus_ctx, &dm), 0);

    send_config_to_nm();
    handle_events();

    return 0;
}

int test_populate_teardown(UNUSED void** state) {
    assert_int_equal(_nm_main(1, &dm, &parser), 0);
    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);
    test_unregister_dummy_be();

    return 0;
}

void test_add_interface(UNUSED void** state) {
    amxd_trans_t trans;
    amxd_object_t* obj = NULL;
    const char* value = NULL;
    amxc_var_t params;

    amxd_trans_init(&trans);
    amxc_var_init(&params);

    amxd_trans_select_pathf(&trans, "Ethernet.Interface.");
    amxd_trans_add_inst(&trans, 0, "ETH0");
    amxd_trans_set_value(cstring_t, &trans, "Name", "eth0");
    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    obj = amxd_dm_findf(&dm, "NetModel.Intf.ethIntf-ETH0.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Alias");
    assert_non_null(value);
    assert_string_equal(value, "ethIntf-ETH0");
    value = GETP_CHAR(&params, "Name");
    assert_non_null(value);
    assert_string_equal(value, "eth0");
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "ETH0");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Ethernet.Interface.1.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "eth_intf");

    amxd_trans_clean(&trans);
    amxc_var_clean(&params);
}

void test_add_link(UNUSED void** state) {
    amxd_trans_t trans;
    amxd_object_t* obj = NULL;
    const char* value = NULL;
    amxc_var_t params;

    amxd_trans_init(&trans);
    amxc_var_init(&params);

    amxd_trans_select_pathf(&trans, "Ethernet.Link.");
    amxd_trans_add_inst(&trans, 0, "ETH0");
    amxd_trans_set_value(cstring_t, &trans, "Name", "eth0");
    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    obj = amxd_dm_findf(&dm, "NetModel.Intf.ethLink-ETH0.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Alias");
    assert_non_null(value);
    assert_string_equal(value, "ethLink-ETH0");
    value = GETP_CHAR(&params, "Name");
    assert_non_null(value);
    assert_string_equal(value, "eth0");
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "ETH0");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Ethernet.Link.1.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "eth_link");

    amxd_trans_clean(&trans);
    amxc_var_clean(&params);
}

void test_add_prefixed_link(UNUSED void** state) {
    amxd_trans_t trans;
    amxd_object_t* obj = NULL;
    const char* value = NULL;
    amxc_var_t params;

    amxd_trans_init(&trans);
    amxc_var_init(&params);

    amxd_trans_select_pathf(&trans, "Ethernet.Link.");
    amxd_trans_add_inst(&trans, 0, "ethLink-ETH1");
    amxd_trans_set_value(cstring_t, &trans, "Name", "eth1");
    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    obj = amxd_dm_findf(&dm, "NetModel.Intf.ethLink-ETH1.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Alias");
    assert_non_null(value);
    assert_string_equal(value, "ethLink-ETH1");
    value = GETP_CHAR(&params, "Name");
    assert_non_null(value);
    assert_string_equal(value, "eth1");
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "ethLink-ETH1");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Ethernet.Link.2.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "eth_link");

    amxd_trans_clean(&trans);
    amxc_var_clean(&params);
}

void test_add_filtered_intf(UNUSED void** state) {
    amxd_object_t* obj = NULL;
    const char* value = NULL;
    amxc_var_t params;

    amxc_var_init(&params);

    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_bridging_populate, root_obj), 0);
    handle_events();

    obj = amxd_dm_findf(&dm, "NetModel.Intf.bridge-lan.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Alias");
    assert_non_null(value);
    assert_string_equal(value, "bridge-lan");
    value = GETP_CHAR(&params, "Name");
    assert_non_null(value);
    assert_string_equal(value, "br-lan");
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "lan");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Bridging.Bridge.1.Port.1.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "bridge");

    obj = amxd_dm_findf(&dm, "NetModel.Intf.port-ETH1.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Alias");
    assert_non_null(value);
    assert_string_equal(value, "port-ETH1");
    value = GETP_CHAR(&params, "Name");
    assert_non_null(value);
    assert_string_equal(value, "eth1");
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "ETH1");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Bridging.Bridge.1.Port.2.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "port");

    obj = amxd_dm_findf(&dm, "NetModel.Intf.bridge-GUEST.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Alias");
    assert_non_null(value);
    assert_string_equal(value, "bridge-GUEST");
    value = GETP_CHAR(&params, "Name");
    assert_non_null(value);
    assert_string_equal(value, "br-guest");
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "GUEST");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Bridging.Bridge.2.Port.1.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "bridge");

    obj = amxd_dm_findf(&dm, "NetModel.Intf.port-ETH2.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Alias");
    assert_non_null(value);
    assert_string_equal(value, "port-ETH2");
    value = GETP_CHAR(&params, "Name");
    assert_non_null(value);
    assert_string_equal(value, "eth2");
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "ETH2");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Bridging.Bridge.2.Port.2.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "port");

    amxc_var_clean(&params);
}

void test_add_existing_intf(UNUSED void** state) {
    amxd_object_t* obj = NULL;
    const char* value = NULL;
    amxc_var_t params;
    amxd_trans_t trans;

    amxc_var_init(&params);
    amxd_trans_init(&trans);

    // Create Intf in NetModel
    amxd_trans_select_pathf(&trans, "NetModel.Intf.");
    amxd_trans_add_inst(&trans, 0, "ethLink-test-intf");
    amxd_trans_set_value(cstring_t, &trans, "Name", "ethLink-test-intf");
    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    // Check values
    obj = amxd_dm_findf(&dm, "NetModel.Intf.ethLink-test-intf.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "");

    //Add existing intf
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_extra_eth_link, root_obj), 0);
    handle_events();

    // Values should be ok
    amxc_var_clean(&params);
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "test-intf");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "Device.Ethernet.Link.3.");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "eth_link");

    amxd_trans_clean(&trans);
    amxc_var_clean(&params);
}

void test_add_referenced_instance(UNUSED void** state) {
    amxd_object_t* obj = NULL;
    amxd_trans_t trans;
    amxc_var_t params;
    const char* value = NULL;
    char* current_flags = NULL;

    amxc_var_init(&params);
    amxd_trans_init(&trans);

    // Check if existing bridge interface does not yet have DHCPv4 flag
    obj = amxd_dm_findf(&dm, "NetModel.Intf.bridge-lan.");
    current_flags = amxd_object_get_value(cstring_t, obj, "Flags", NULL);
    assert_non_null(current_flags);
    assert_string_equal(current_flags, "bridge");
    free(current_flags);

    // Create new NM Intf with empty InterfacePath
    amxd_trans_select_pathf(&trans, "NetModel.Intf.");
    amxd_trans_add_inst(&trans, 0, "port-extra-delayed");
    amxd_trans_set_value(cstring_t, &trans, "Name", "port-extra-delayed");
    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    // Check values
    obj = amxd_dm_findf(&dm, "NetModel.Intf.port-extra-delayed.");
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "InterfaceAlias");
    assert_non_null(value);
    assert_string_equal(value, "");
    value = GETP_CHAR(&params, "InterfacePath");
    assert_non_null(value);
    assert_string_equal(value, "");
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "");

    // Add DHCPv4 Client instances
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_dhcpv4_populate, root_obj), 0);
    handle_events();

    // Check if existing bridge interface was found and flags was added
    obj = amxd_dm_findf(&dm, "NetModel.Intf.bridge-lan.");
    current_flags = amxd_object_get_value(cstring_t, obj, "Flags", NULL);
    assert_non_null(current_flags);
    assert_string_equal(current_flags, "bridge dhcpv4");
    free(current_flags);

    // Add interface we are listening for
    assert_int_equal(amxo_parser_parse_file(&parser, odl_mock_extra_bridge_port, root_obj), 0);
    handle_events();

    // check if dhcpv4 flag was applied
    obj = amxd_dm_findf(&dm, "NetModel.Intf.port-extra.");
    current_flags = amxd_object_get_value(cstring_t, obj, "Flags", NULL);
    assert_non_null(current_flags);
    assert_string_equal(current_flags, "port dhcpv4");
    free(current_flags);

    // Update the previously created NM Intf with an InterfacePath
    amxd_trans_clean(&trans);
    amxd_trans_select_pathf(&trans, "NetModel.Intf.port-extra-delayed.");
    amxd_trans_set_value(cstring_t, &trans, "InterfacePath", "Device.Bridging.Bridge.1.Port.4.");
    assert_int_equal(amxd_trans_apply(&trans, &dm), 0);
    handle_events();

    // Check if the dhcpv4 flag is added
    obj = amxd_dm_findf(&dm, "NetModel.Intf.port-extra-delayed.");
    amxc_var_clean(&params);
    amxd_object_get_params(obj, &params, amxd_dm_access_protected);
    value = GETP_CHAR(&params, "Flags");
    assert_non_null(value);
    assert_string_equal(value, "dhcpv4");

    amxd_trans_clean(&trans);
    amxc_var_clean(&params);
}
