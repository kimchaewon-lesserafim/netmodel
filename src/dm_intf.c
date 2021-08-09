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
#include <string.h>
#include <stdio.h>

#include <debug/sahtrace.h>

#include "intf.h"
#include "traverse.h"
#include "dm_intf.h"

#define ME "netmodel"

enum link_layer {
    UPPER,
    LOWER
};

enum link_action {
    LINK,
    UNLINK
};

static void update_link_intf(amxd_trans_t* trans,
                             const char* obj_path,
                             const char* me,
                             const char* target,
                             bool added) {
    amxd_object_t* object = NULL;
    amxd_object_t* instance = NULL;

    object = amxd_dm_findf(nm_get_dm(), obj_path, me);
    instance = amxd_object_findf(object, "%s", target);
    if(added) {
        if(instance == NULL) {
            amxd_trans_select_object(trans, object);
            amxd_trans_add_inst(trans, 0, target);
            amxd_trans_set_value(cstring_t, trans, "Name", target);
        }
    } else {
        if(instance != NULL) {
            amxd_trans_select_object(trans, object);
            amxd_trans_del_inst(trans, 0, target);
        }
    }
}

static void intf_link_handler(intf_t* ulintf, intf_t* llintf, bool value, UNUSED void* userdata) {
    amxd_trans_t trans;
    amxd_status_t status = amxd_status_unknown_error;
    const char* ulintf_str = intf_name(ulintf);
    const char* llintf_str = intf_name(llintf);

    SAH_TRACEZ_INFO(ME, "%s dependency %s -> %s", value ? "Added" : "Removed", ulintf_str, llintf_str);
    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    update_link_intf(&trans, "NetModel.Intf.%s.LLIntf.", ulintf_str, llintf_str, value);
    update_link_intf(&trans, "NetModel.Intf.%s.ULIntf.", llintf_str, ulintf_str, value);

    status = amxd_trans_apply(&trans, nm_get_dm());
    if(status != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to update upper/lower layer interfaces");
    }

    update_queries(REASON_LINK);

    amxd_trans_clean(&trans);
}

void init_intf(void) {
    intf_init_interfaces();
    intf_add_linklistener(NULL, NULL, intf_link_handler, NULL, true);
}

void cleanup_intf(void) {
    intf_del_linklistener(NULL, NULL, intf_link_handler, NULL, true);
    while(intf_first() != NULL) {
        intf_destroy(intf_first());
    }
}

void _interface_added(UNUSED const char* const sig_name,
                      const amxc_var_t* const data,
                      UNUSED void* const priv) {
    const char* name = NULL;
    intf_t* intf = NULL;
    amxd_object_t* obj = NULL;
    amxd_object_t* inst = NULL;

    obj = amxd_dm_signal_get_object(nm_get_dm(), data);
    when_null(obj, exit);

    name = GET_CHAR(data, "name");
    if(intf_find(name) == NULL) {
        intf = intf_create(name);
    }
    when_null(intf, exit);

    inst = amxd_object_findf(obj, "%s", name);
    when_null(inst, exit);

    inst->priv = intf;

    update_queries(REASON_INTF);

exit:
    return;
}

void _interface_removed(UNUSED const char* const sig_name,
                        const amxc_var_t* const data,
                        UNUSED void* const priv) {
    const char* name = NULL;
    intf_t* intf = NULL;

    name = GET_CHAR(data, "name");
    intf = intf_find(name);
    if(intf != NULL) {
        intf_destroy(intf);
    }
}

static void ul_ll_updated(const amxc_var_t* data,
                          enum link_layer layer,
                          enum link_action action) {
    amxd_object_t* obj = NULL;
    const char* ulintf = NULL;
    const char* llintf = NULL;
    intf_t* ul = NULL;
    intf_t* ll = NULL;

    obj = amxd_dm_signal_get_object(nm_get_dm(), data);
    when_null(obj, exit);

    ulintf = layer == UPPER ? amxd_object_get_name(amxd_object_get_parent(obj), AMXD_OBJECT_NAMED) : GET_CHAR(data, "name");
    llintf = layer == UPPER ? GET_CHAR(data, "name") : amxd_object_get_name(amxd_object_get_parent(obj), AMXD_OBJECT_NAMED);

    ul = intf_find(ulintf);
    ll = intf_find(llintf);
    when_null(ul, exit);
    when_null(ll, exit);

    if(action == LINK) {
        intf_link(ul, ll);
    } else {
        intf_unlink(ul, ll);
    }

exit:
    return;
}

void _ulintf_added(UNUSED const char* const sig_name,
                   const amxc_var_t* const data,
                   UNUSED void* const priv) {
    ul_ll_updated(data, LOWER, LINK);
}

void _llintf_added(UNUSED const char* const sig_name,
                   const amxc_var_t* const data,
                   UNUSED void* const priv) {
    ul_ll_updated(data, UPPER, LINK);
}

void _ulintf_removed(UNUSED const char* const sig_name,
                     const amxc_var_t* const data,
                     UNUSED void* const priv) {
    ul_ll_updated(data, LOWER, UNLINK);
}

void _llintf_removed(UNUSED const char* const sig_name,
                     const amxc_var_t* const data,
                     UNUSED void* const priv) {
    ul_ll_updated(data, UPPER, UNLINK);
}

static amxp_expr_status_t nm_custom_field_fetcher(amxp_expr_t* expr,
                                                  amxc_var_t* value,
                                                  const char* path,
                                                  void* priv) {
    amxp_expr_status_t status = amxp_expr_status_unknown_error;
    amxd_object_t* intf_obj = (amxd_object_t*) priv;
    intf_t* intf = (intf_t*) intf_obj->priv;

    if(path[0] == '.') {
        // Field is object path.
        status = amxd_object_expr_get_field(expr, value, path, intf_obj);
    } else {
        // Field is flag.
        amxc_var_set(bool, value, amxc_set_has_flag(intf_flagset(intf), path));
        status = amxp_expr_status_ok;
    }

    return status;
}

static bool nm_intf_matches(amxd_object_t* intf,
                            amxp_expr_t* expression) {
    return amxp_expr_evaluate(expression, nm_custom_field_fetcher, intf, NULL);
}

void _intf_flags_changed(UNUSED const char* const sig_name,
                         const amxc_var_t* const data,
                         UNUSED void* const priv) {

    amxd_object_t* object = amxd_dm_signal_get_object(nm_get_dm(), data);
    amxo_parser_apply_mibs(nm_get_parser(), object, nm_intf_matches);

    update_queries(REASON_FLAG);
}

void _intf_status_changed(UNUSED const char* const sig_name,
                         const amxc_var_t* const data,
                         UNUSED void* const priv) {

    amxd_object_t* object = amxd_dm_signal_get_object(nm_get_dm(), data);
    amxo_parser_apply_mibs(nm_get_parser(), object, nm_intf_matches);

    update_queries(REASON_INTF);
}

amxd_status_t _isUp(amxd_object_t* object,
                    UNUSED amxd_function_t* func,
                    UNUSED amxc_var_t* args,
                    amxc_var_t* ret) {

    amxp_expr_status_t status = amxp_expr_status_unknown_error;
    intf_t* intf = NULL;

    intf = (intf_t*) object->priv;
    if(intf == NULL) {
        SAH_TRACEZ_ERROR(ME, "failed to get interface");
        status = amxd_status_parameter_not_found;
        goto exit;
    }
    amxc_var_set(bool, ret, intf_is_up(intf->name));

    status = amxd_status_ok;
exit:
    return status;
}
