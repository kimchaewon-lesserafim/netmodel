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

/*static amxd_status_t query_update_dm(UNUSED query_t* q, UNUSED bool added) {

    //Add/remove/update
    //Add
    //create object + update
    //
    // Update
    //if id -> find object
    //set object params to query values (subscribers, description, result)
    //
    //remove
    //find object
    //remove object
    return amxd_status_ok;

}*/

static void query_open_handler(UNUSED query_t* q,UNUSED void* userdata) {
// create obj, fill all params
SAH_TRACEZ_ERROR(ME, "open handler");
}

static void query_close_handler(UNUSED query_t* q,UNUSED  void* userdata) {
// remove obj
SAH_TRACEZ_ERROR(ME, "close handler");
}

static void query_alter_handler(UNUSED query_t* q,UNUSED  void* userdata) {
// update subscribers
SAH_TRACEZ_ERROR(ME, "alter handler");
}

static void query_trigger_handler(UNUSED query_t* q, UNUSED void* userdata) {
// update result
SAH_TRACEZ_ERROR(ME, "trigger handler");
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
}

void cleanup_queries(void) {
    query_del_listener(&query_listener, NULL);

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

    amxc_var_dump(args, STDOUT_FILENO);
    SAH_TRACEZ_INFO(ME, "type of args variable is %s", amxc_var_type_name_of(args));
    // Subscriber and function are mandatory -> checked by amx when calling fn...
    sub_var = amxc_var_take_key(args, "subscriber");
    cl_var = amxc_var_take_key(args, "class");
    sub = amxc_var_constcast(cstring_t, sub_var);
    // Check if fn is whitelisted/supported -> find query class
    cl = query_class_find(amxc_var_constcast(cstring_t, cl_var));
    if(cl == NULL) {
        SAH_TRACEZ_ERROR(ME, "Invalid query class");
        goto exit;
    }
    // Open query
    query = query_open(sub, cl, object, args, &status);
    when_null(query, exit);

    // Dm should have been updated by now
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

    sub_var = amxc_var_take_key(args, "subscriber");
    cl_var = amxc_var_take_key(args, "class");
    sub = amxc_var_constcast(cstring_t, sub_var);
    // Check if fn is whitelisted/supported -> find query class
    cl = query_class_find(amxc_var_constcast(cstring_t, cl_var));
    if(cl == NULL) {
        SAH_TRACEZ_ERROR(ME, "Invalid query class");
        goto exit;
    }
    // query_close
    query_close(sub, cl, object, args);

    status = amxd_status_ok;

exit:
    amxc_var_delete(&sub_var);
    amxc_var_delete(&cl_var);
    return status;
}
