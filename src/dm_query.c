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
#include <debug/sahtrace.h>

#include "dm_intf.h"
#include "query.h"

#define ME "netmodel"

typedef enum {
    QUERY_OPEN,
    QUERY_ALTER,
    QUERY_TRIGGER,
    QUERY_CLOSE
} query_op_t;

static amxd_status_t query_update_dm(query_t* q, query_op_t op) {
    amxd_trans_t trans;
    amxd_status_t status = amxd_status_unknown_error;
    amxd_object_t* obj = NULL;
    amxd_object_t* instance = NULL;
    char* str = NULL;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    obj = amxd_object_findf(query_intf(q), "Query.");
    instance = amxd_object_findf(obj, "%d", query_id(q));
    amxd_trans_select_object(&trans, obj);

    switch(op) {
        case QUERY_OPEN:
            amxd_trans_add_inst(&trans, query_id(q), NULL);
            str = query_describe(q);
            amxd_trans_set_value(cstring_t, &trans, "Description", str);
            break;
        case QUERY_ALTER:
            amxd_trans_select_object(&trans, instance);
            str = amxc_set_to_string(query_subscribers(q));
            amxd_trans_set_value(cstring_t, &trans, "Subscribers", str);
            break;
        case QUERY_TRIGGER:
            amxd_trans_select_object(&trans, instance);
            str = amxc_var_dyncast(cstring_t, query_result(q));
            amxd_trans_set_value(cstring_t, &trans, "ResultString", str);
            break;
        case QUERY_CLOSE:
            amxd_trans_del_inst(&trans, query_id(q), NULL);
            break;
    }

    status = amxd_trans_apply(&trans, nm_get_dm());
    if(op == QUERY_OPEN) {
        instance = amxd_object_findf(obj, "%d", query_id(q));
        if (instance != NULL) {
            instance->priv = q;
        }
    }
    amxd_trans_clean(&trans);
    free(str);

    return status;
}

static void query_open_handler(query_t* q,UNUSED void* userdata) {
    if(query_update_dm(q, QUERY_OPEN) != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to create Query instance");
    }
}

static void query_close_handler(UNUSED query_t* q,UNUSED  void* userdata) {
    if(query_update_dm(q, QUERY_CLOSE) != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to delete Query instance");
    }
}

static void query_alter_handler(query_t* q,UNUSED  void* userdata) {
    if(query_update_dm(q, QUERY_ALTER) != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to update Query subscribers");
    }
}

static void query_trigger_handler(query_t* q, UNUSED void* userdata) {
    if(query_update_dm(q, QUERY_TRIGGER) != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to update Query result");
    }
}

static query_listener_t query_listener = {
    query_open_handler,
    query_close_handler,
    query_alter_handler,
    query_trigger_handler
};

void init_queries(void) {
    query_add_listener(&query_listener, NULL);
    query_class_register("hasFlag");
    query_class_register("isUp");
}

void cleanup_queries(void) {
    query_class_t* cl = query_class_first();

    query_del_listener(&query_listener, NULL);
    while(cl != NULL) {
        query_class_t* c = cl;
        cl = query_class_next(cl);
        query_class_unregister(c);
    }
}

void update_queries(enum query_update_reason reason) {
    SAH_TRACEZ_INFO(ME, "Retriggering queries, reason: %d", reason);
    query_class_t *cl = NULL;
    for(cl = query_class_first(); cl != NULL; cl = query_class_next(cl)) {
        query_t* q = NULL;
        for(q = query_first(cl); q != NULL; q = query_next(q)) {
            /*
            const char* traverse = GET_ARG(&q->args, "traverse");
            const char* cond = GET_ARG(&q->args, "condition");
            switch(reason) {
                case LINK:
                    break;
                case FLAG:
                    const char* fl = GET_ARG(&q->args, "flag");
                    break;
                case INTF:
                    break;
            }*/
            query_invalidate(q);
            // link -> traverse != this || all, or traverse not set (default = down)
            // flag -> if query args contain this flag, or condition args contain this flag, or if flag == up && query is isUP
            // intf -> if traverse == all
        }
    }
}

amxd_status_t _openQuery(amxd_object_t* object,
                         UNUSED amxd_function_t* func,
                         amxc_var_t* args,
                         amxc_var_t* ret) {
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t* sub_var = NULL;
    amxc_var_t* cl_var = NULL;
    const char* sub = NULL;
    query_t* query = NULL;
    query_class_t* cl = NULL;

    // Subscriber & class should not be passed to the query function args
    // so we take them out of the args variant
    sub_var = amxc_var_take_key(args, "subscriber");
    sub = amxc_var_constcast(cstring_t, sub_var);

    cl_var = amxc_var_take_key(args, "class");
    cl = query_class_find(amxc_var_constcast(cstring_t, cl_var));
    if(cl == NULL) {
        SAH_TRACEZ_ERROR(ME, "Invalid query class");
        goto exit;
    }
    query = query_open(sub, cl, object, args, &status);
    when_null(query, exit);

    amxc_var_set(uint32_t, ret, query_id(query));
    status = amxd_status_ok;

exit:
    amxc_var_delete(&sub_var);
    amxc_var_delete(&cl_var);
    return status;
}

amxd_status_t _closeQuery(UNUSED amxd_object_t* object,
                          UNUSED amxd_function_t* func,
                          amxc_var_t* args,
                          UNUSED amxc_var_t* ret) {
    amxd_status_t status = amxd_status_unknown_error;
    const char* sub = NULL;
    query_class_t* cl= NULL;
    amxc_var_t* sub_var = NULL;
    amxc_var_t* cl_var = NULL;

    amxc_var_dump(args, STDOUT_FILENO);

    // Subscriber & class should not be passed to the query function args
    // so we take them out of the args variant
    sub_var = amxc_var_take_key(args, "subscriber");
    cl_var = amxc_var_take_key(args, "class");
    sub = amxc_var_constcast(cstring_t, sub_var);
    cl = query_class_find(amxc_var_constcast(cstring_t, cl_var));
    if(cl == NULL) {
        SAH_TRACEZ_ERROR(ME, "Invalid query class");
        goto exit;
    }
    query_close(sub, cl, object, args);

    status = amxd_status_ok;

exit:
    amxc_var_delete(&sub_var);
    amxc_var_delete(&cl_var);
    return status;
}
amxd_status_t _getResult(amxd_object_t* object,
                          UNUSED amxd_function_t* func,
                          UNUSED amxc_var_t* args,
                          UNUSED amxc_var_t* ret) {
    amxd_status_t status = amxd_status_unknown_error;
    char* query_result = amxd_object_get_value(cstring_t, object, "ResultString", NULL);
    if (!query_result) {
        SAH_TRACEZ_WARNING(ME, "Could not get ResultString");
        goto exit;
    }

    amxc_var_set(cstring_t, ret, query_result);

    free(query_result);
    status = amxd_status_ok;

exit:
    return status;
}

amxd_status_t _query_removed(amxd_object_t *object,
                             UNUSED amxd_param_t *param,
                             UNUSED amxd_action_t reason,
                             UNUSED const amxc_var_t * const args,
                             UNUSED amxc_var_t * const retval,
                             UNUSED void *priv) {
    // Query will be removed
    // add trace to check when exactly this will be called, on instance removal or on template object removal
    amxd_object_type_t type = amxd_object_get_type(object);
    char* obj_path = amxd_object_get_path(object, AMXD_OBJECT_INDEXED);
    SAH_TRACEZ_INFO(ME, "Calling query removed action fn, object name = %s, object type = %d", obj_path, type);
    free(obj_path);

    // Check if object is template or instance
    // if template -> do nothing or remove all queries? -> do nothing, we will get calls for each instance object
    // if instance -> remove internal query structure
    if(amxd_object_get_type(object) == amxd_object_instance) {
        query_t*q = (query_t*)object->priv;
        if(q != NULL) {
            query_destroy(q);
        }
    }

    return amxd_status_ok;
}
