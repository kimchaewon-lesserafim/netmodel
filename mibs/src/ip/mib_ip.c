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

/**********************************************************
* Function Prototypes
**********************************************************/

void _mib_removed(const char* const sig_name,
                  const amxc_var_t* const data,
                  void* const priv);

void _mib_added(const char* const sig_name,
                const amxc_var_t* const data,
                void* const priv);

/**********************************************************
* Functions
**********************************************************/

static amxd_trans_t* nm_trans_create(const amxd_object_t* const object) {
    amxd_trans_t* trans = NULL;

    when_failed(amxd_trans_new(&trans), exit);
    amxd_trans_set_attr(trans, amxd_tattr_change_ro, true);
    amxd_trans_select_object(trans, object);

exit:
    return trans;
}

static void nm_trans_apply(amxd_trans_t* trans) {
    when_null(trans, exit);

    if(amxd_trans_apply(trans, nm_get_dm()) != amxd_status_ok) {
        SAH_TRACEZ_WARNING(ME, "Failed to apply transaction");
    }

    amxd_trans_delete(&trans);

exit:
    return;
}

static void set_initial_values(const amxd_object_t* const object,
                               const amxc_var_t* const values) {
    amxc_string_t str;
    amxd_trans_t* trans = nm_trans_create(object);
    const char* status = GETP_CHAR(values, "Status") == NULL ? "Unknown" : GETP_CHAR(values, "Status");

    when_null(trans, exit);
    amxc_string_init(&str, 0);
    amxc_string_setf(&str, "Device.%s", amxc_var_key(values));

    amxd_trans_set_param(trans, "Status_ext", GETP_ARG(values, "Status"));
    amxd_trans_set_value(cstring_t, trans, "InterfacePath", amxc_string_get(&str, 0));
    amxd_trans_set_param(trans, "InterfaceAlias", GETP_ARG(values, "Alias"));
    amxd_trans_set_param(trans, "NetDevName", GETP_ARG(values, "Name"));
    amxd_trans_set_value(bool, trans, "Status", strcmp(status, "Up") == 0);
    amxd_trans_set_param(trans, "Enable", GETP_ARG(values, "Enable"));

    nm_trans_apply(trans);

exit:
    amxc_string_clean(&str);
    return;
}

static void status_cb(UNUSED const char* const sig_name,
                      const amxc_var_t* const data,
                      void* const priv) {
    amxd_object_t* obj = (amxd_object_t*) priv;
    const char* status = GETP_CHAR(data, "parameters.Status.to");
    amxd_trans_t* trans = nm_trans_create(obj);
    when_null(trans, exit);

    amxd_trans_set_param(trans, "Status_ext", GETP_ARG(data, "parameters.Status.to"));
    amxd_trans_set_value(bool, trans, "Status", strcmp("Up", status) == 0);

    nm_trans_apply(trans);

exit:
    return;
}

static void enable_cb(UNUSED const char* const sig_name,
                      const amxc_var_t* const data,
                      void* const priv) {
    amxd_object_t* obj = (amxd_object_t*) priv;
    amxd_trans_t* trans = nm_trans_create(obj);
    when_null(trans, exit);

    amxd_trans_set_param(trans, "Enable", GETP_ARG(data, "parameters.Enable.to"));

    nm_trans_apply(trans);

exit:
    return;
}

static int subscribe(amxd_object_t* const object) {
    int ret = -1;
    amxc_var_t data;
    amxc_var_t* var = NULL;
    amxc_string_t str;
    const char* name = amxd_object_get_name(object, AMXD_OBJECT_NAMED);

    amxc_var_init(&data);
    amxc_string_init(&str, 0);

    amxc_string_setf(&str, "path in search_path('IP.Interface.[Alias == \"%s\"].') && "
                     "contains('parameters.Status')", name);
    ret = amxb_subscribe(ctx, "IP.Interface.", amxc_string_get(&str, 0), status_cb, object);
    if(ret != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Failed to subscribe for object IP.Interface. with expression %s, ret = %d", amxc_string_get(&str, 0), ret);
        goto exit;
    }

    amxc_string_setf(&str, "path in search_path('IP.Interface.[Alias == \"%s\"].') && "
                     "contains('parameters.Enable')", name);
    ret = amxb_subscribe(ctx, "IP.Interface.", amxc_string_get(&str, 0), enable_cb, object);
    if(ret != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Failed to subscribe for object IP.Interface. with expression %s, ret = %d", amxc_string_get(&str, 0), ret);
        goto exit;
    }

    amxc_string_setf(&str, "IP.Interface.[Alias == '%s'].", name);
    ret = amxb_get(ctx, amxc_string_get(&str, 0), 0, &data, 5);
    if(ret != AMXB_STATUS_OK) {
        SAH_TRACEZ_ERROR(ME, "Failed to get object(s): %s", amxc_string_get(&str, 0));
        goto exit;
    }

    var = GETP_ARG(&data, "0.0");
    when_null(var, exit);

    SAH_TRACEZ_INFO(ME, "Setting initial values for Intf %s", name);
    set_initial_values(object, var);

    ret = 0;

exit:
    amxc_var_clean(&data);
    amxc_string_clean(&str);
    return ret;
}

static int unsubscribe(amxd_object_t* const object) {
    int ret = -1;
    amxd_trans_t* trans = NULL;
    const char* remote_obj_path = amxd_object_get_value(cstring_t, object, "InterfacePath", NULL);
    when_str_empty(remote_obj_path, exit);

    trans = nm_trans_create(object);
    when_null(trans, exit);

    amxb_unsubscribe(ctx, "IP.Interface.", status_cb, object);
    amxb_unsubscribe(ctx, "IP.Interface.", enable_cb, object);

    amxd_trans_set_value(cstring_t, trans, "Status_ext", "Unknown");
    amxd_trans_set_value(cstring_t, trans, "InterfacePath", "");
    amxd_trans_set_value(cstring_t, trans, "InterfaceAlias", "");

    nm_trans_apply(trans);

    ret = 0;

exit:
    return ret;
}

static int CONSTRUCTOR mib_init(void) {
    int ret = -1;

    SAH_TRACEZ_INFO(ME, "Mib init triggered");

    ctx = amxb_be_who_has("IP.Interface.");
    if(NULL == ctx) {
        SAH_TRACEZ_ERROR(ME, "Could not find provider for IP.Interface.");
        goto exit;
    }

    ret = 0;

exit:
    return ret;
}

static int DESTRUCTOR mib_clean(void) {
    SAH_TRACEZ_INFO(ME, "Mib clean triggered");
    ctx = NULL;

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
