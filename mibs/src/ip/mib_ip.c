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
#include <stdint.h>
#include <ctype.h>

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxo/amxo.h>
#include <amxb/amxb.h>
#include <debug/sahtrace.h>

#include "netmodel.h"

/**********************************************************
* Macro definitions
**********************************************************/

#define ME "ip_mib"

/**********************************************************
* Type definitions
**********************************************************/

/**********************************************************
* Variable declarations
**********************************************************/

static amxb_bus_ctx_t* ctx = NULL;
static amxc_var_t local_storage;

/**********************************************************
* Function Prototypes
**********************************************************/

void _mib_removed(const char* const sig_name,
                  const amxc_var_t* const data,
                  void* const priv);

void _mib_added(const char* const sig_name,
                const amxc_var_t* const data,
                void* const priv);

void _intf_status_ext_changed(const char* const sig_name,
                              const amxc_var_t* const data,
                              void* const priv);

/**********************************************************
* Functions
**********************************************************/

static void set_nm_var_str(const amxd_object_t* const object, const char* const name, const char* const value) {
    amxd_trans_t trans;
    amxd_status_t status = amxd_status_unknown_error;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(&trans, object);
    amxd_trans_set_value(cstring_t, &trans, name, value);
    status = amxd_trans_apply(&trans, nm_get_dm());
    if(status != amxd_status_ok) {
        SAH_TRACEZ_WARNING(ME, "Failed to set parameter %s", name);
    }

    amxd_trans_clean(&trans);
}

static void set_rm_var_str(amxd_object_t* const object, const char* const name, const char* const value) {
    amxc_var_t values;
    amxc_var_t ret;
    int status = AMXB_ERROR_UNKNOWN;
    const char* remote_obj_path = amxd_object_get_cstring_t(object, "InterfacePath", NULL);

    amxc_var_init(&values);
    amxc_var_init(&ret);
    amxc_var_set_type(&values, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &values, name, value);

    status = amxb_set(ctx, remote_obj_path, &values, &ret, 5);
    if(status != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Failed to set %s to %s for object %s", name, value, remote_obj_path);
    }

    amxc_var_clean(&ret);
    amxc_var_clean(&values);
}

static void cb(UNUSED const char* const sig_name, const amxc_var_t* const data, void* const priv) {
    amxd_object_t* obj = (amxd_object_t*)priv;

    set_nm_var_str(obj, "Status_ext", GETP_CHAR(data, "parameters.Status.to"));
    //set_nm_var_str(obj, "Status_ext", GETP_CHAR(data, "parameters.LastName.to"));
}

static int subscribe(amxd_object_t* const object) {
    int ret = -1;
    amxc_var_t data;
    amxc_var_t* var = NULL;
    amxc_string_t str;
    const char* name = amxd_object_get_name(object, AMXD_OBJECT_NAMED);
    const char* expr = "notification == 'dm:object-changed' && contains('parameters.Status.to')";
    //const char* expr = "notification == 'dm:object-changed' && contains('parameters.LastName.to')";
    const char* remote_obj_path = NULL;

    amxc_var_init(&data);
    amxc_string_init(&str, 0);
    amxc_string_setf(&str, "IP.Interface.[Alias == '%s'].", name);
    //amxc_string_setf(&str, "Phonebook.Contact.[FirstName == '%s'].", name);

    ret = amxb_get(ctx, amxc_string_get(&str, 0), 0, &data, 5);
    if(ret != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Failed to get object(s): %s", amxc_string_get(&str, 0));
        goto exit;
    }

    var = GETI_ARG(&data, 0);
    when_null(var, exit);
    var = GETI_ARG(var, 0);
    when_null(var, exit);
    remote_obj_path = amxc_var_key(var);

    SAH_TRACEZ_INFO(ME, "Going to subscribe on object %s with expr %s", remote_obj_path, expr);

    ret = amxb_subscribe(ctx, remote_obj_path, expr, cb, object);
    if(ret != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Failed to subscribe for object %s, ret = %d", remote_obj_path, ret);
        goto exit;
    }

    set_nm_var_str(object, "Status_ext", GETP_CHAR(var, "Status"));
    //set_nm_var_str(object, "Status_ext", GETP_CHAR(var, "LastName"));
    set_nm_var_str(object, "InterfacePath", remote_obj_path);

    ret = 0;

exit:
    amxc_var_clean(&data);
    amxc_string_clean(&str);
    return ret;
}

static int unsubscribe(amxd_object_t* const object) {
    int ret = -1;
    const char* remote_obj_path = amxd_object_get_cstring_t(object, "InterfacePath", NULL);
    when_str_empty(remote_obj_path, exit);

    amxb_unsubscribe(ctx, remote_obj_path, cb, object);

    set_nm_var_str(object, "Status_ext", "Unknown");
    set_nm_var_str(object, "InterfacePath", "");

    ret = 0;

exit:
    return ret;
}

static int __attribute__((constructor)) mib_init(void) {
    int ret = -1;

    SAH_TRACEZ_INFO(ME, "Mib init triggered");

    ctx = amxb_be_who_has("IP.Interface.");
    //ctx = amxb_be_who_has("Phonebook.Contact.");
    if (NULL == ctx) {
        SAH_TRACEZ_ERROR(ME, "Could not find provider for IP.Interface.");
        //SAH_TRACEZ_ERROR(ME, "Could not find provider for Phonebook.Contact.");
        goto exit;
    }

    amxc_var_init(&local_storage);
    amxc_var_set_type(&local_storage, AMXC_VAR_ID_HTABLE);

    ret = 0;

exit:
    return ret;
}

static int __attribute__((destructor)) mib_clean(void) {
    SAH_TRACEZ_INFO(ME, "Mib clean triggered");
    ctx = NULL;
    amxc_var_clean(&local_storage);

    return 0;
}

void _mib_added(UNUSED const char* const sig_name,
                const amxc_var_t* const data,
                UNUSED void* const priv) {
    amxd_object_t* obj = amxd_dm_signal_get_object(nm_get_dm(), data);
    when_null(obj, exit);

    subscribe(obj);

exit:
    return;
}

void _mib_removed(UNUSED const char* const sig_name,
                  const amxc_var_t* const data,
                  UNUSED void* const priv) {
    amxd_object_t* obj = amxd_dm_signal_get_object(nm_get_dm(), data);
    when_null(obj, exit);

    unsubscribe(obj);

exit:
    return;
}

void _intf_status_ext_changed(UNUSED const char* const sig_name,
                              const amxc_var_t* const data,
                              UNUSED void* const priv) {
    const char* status = GETP_CHAR(data, "parameters.Status_ext.to");
    amxd_object_t* obj = amxd_dm_signal_get_object(nm_get_dm(), data);
    when_null(obj, exit);

    //set_rm_var_str(obj, "LastName", status);
    set_rm_var_str(obj, "Status", status);
exit:
    return;
}
