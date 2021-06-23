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
#include "flags.h"

#define ME "netmodel"

enum flag_op {
    ADD,
    REMOVE,
    SEARCH
};

static bool iterate_flag_list(const char* flags,
                              const char* new_flag,
                              amxc_string_t* str,
                              enum flag_op op) {
    amxc_llist_t list;
    bool found = false;

    amxc_llist_init(&list);

    if(flags != NULL) {
        amxc_string_init(str, strlen(flags) + 1);
        amxc_string_set(str, flags);

        amxc_string_split_to_llist(str, &list, ' ');
        amxc_string_clean(str);
    }

    amxc_llist_for_each(it, &list) {
        amxc_string_t* flag = amxc_string_from_llist_it(it);
        if(strcmp(amxc_string_get(flag, 0), new_flag) == 0) {
            found = true;
            if(op == REMOVE) {
                amxc_llist_it_take(it);
                amxc_string_delete(&flag);
            }
            break;
        }
    }
    if(!found && (op == ADD)) {
        amxc_llist_add_string(&list, new_flag);
    }

    if((op == ADD) || (op == REMOVE)) {
        if(amxc_llist_is_empty(&list)) {
            amxc_string_init(str, 1);
            amxc_string_set(str, "");
        } else {
            amxc_string_init(str, 0);
            amxc_string_join_llist(str, &list, ' ');
        }
    }

    amxc_llist_clean(&list, amxc_string_list_it_free);

    return found;
}

static amxd_status_t update_flags(amxd_object_t* object,
                                  const char* new_flags,
                                  enum flag_op op) {
    amxd_status_t status = amxd_status_unknown_error;
    char* flags = NULL;
    amxc_string_t str;
    amxd_trans_t trans;

    amxd_trans_init(&trans);

    // Get flag list from intf object (this may be NULL)
    flags = amxd_object_get_value(cstring_t, object, "Flags", NULL);

    iterate_flag_list(flags, new_flags, &str, op);

    amxd_trans_select_object(&trans, object);
    amxd_trans_set_value(cstring_t, &trans, "Flags", amxc_string_get(&str, 0));
    status = amxd_trans_apply(&trans, nm_get_dm());
    if(status != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME, "Failed to update flags");
        goto exit;
    }

    status = amxd_status_ok;

exit:
    free(flags);
    amxc_string_clean(&str);
    amxd_trans_clean(&trans);
    return status;
}

amxd_status_t intf_set_flag(amxd_object_t* intf,
                            const char* flag) {
    return update_flags(intf, flag, ADD);
}

amxd_status_t intf_clear_flag(amxd_object_t* intf,
                              const char* flag) {
    return update_flags(intf, flag, REMOVE);
}

bool intf_has_flag(amxd_object_t* intf,
                   const char* flag) {
    char* flags = NULL;
    bool ret = false;
    amxc_string_t str;

    flags = amxd_object_get_value(cstring_t, intf, "Flags", NULL);
    ret = iterate_flag_list(flags, flag, &str, SEARCH);

    free(flags);
    amxc_string_clean(&str);

    return ret;
}
