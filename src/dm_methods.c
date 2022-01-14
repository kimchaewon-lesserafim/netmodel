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

#include "intf.h"
#include "dm_netmodel.h"
#include "populate.h"

#define ME "netmodel"

static amxd_status_t parse_link_args(amxc_var_t* args, intf_t** ulintf, intf_t** llintf) {

    amxd_status_t status = amxd_status_unknown_error;
    const char* ulintf_name = NULL;
    const char* llintf_name = NULL;
    intf_t* ul = NULL;
    intf_t* ll = NULL;

    ulintf_name = GET_CHAR(args, "ulintf");
    llintf_name = GET_CHAR(args, "llintf");

    ul = intf_find(ulintf_name);
    ll = intf_find(llintf_name);

    if(ul == NULL) {
        SAH_TRACEZ_ERROR(ME, "ulintf not found: %s", ulintf_name);
        status = amxd_status_invalid_function_argument;
        goto exit;
    }

    if(ll == NULL) {
        SAH_TRACEZ_ERROR(ME, "llintf not found: %s", llintf_name);
        status = amxd_status_invalid_function_argument;
        goto exit;
    }

    *ulintf = ul;
    *llintf = ll;
    status = amxd_status_ok;

exit:
    return status;
}

amxd_status_t _linkIntfs(UNUSED amxd_object_t* object,
                         UNUSED amxd_function_t* func,
                         amxc_var_t* args,
                         UNUSED amxc_var_t* ret) {
    amxd_status_t status = amxd_status_unknown_error;
    intf_t* ulintf = NULL;
    intf_t* llintf = NULL;

    status = parse_link_args(args, &ulintf, &llintf);
    if(status == amxd_status_ok) {
        intf_link(ulintf, llintf);
    }

    return status;
}

amxd_status_t _unlinkIntfs(UNUSED amxd_object_t* object,
                           UNUSED amxd_function_t* func,
                           amxc_var_t* args,
                           UNUSED amxc_var_t* ret) {
    amxd_status_t status = amxd_status_unknown_error;
    intf_t* ulintf = NULL;
    intf_t* llintf = NULL;

    status = parse_link_args(args, &ulintf, &llintf);
    if(status == amxd_status_ok) {
        intf_unlink(ulintf, llintf);
    }

    return status;
}

amxd_status_t _scanMibDir(UNUSED amxd_object_t* object,
                          UNUSED amxd_function_t* func,
                          amxc_var_t* args,
                          UNUSED amxc_var_t* ret) {
    amxd_status_t status = amxd_status_unknown_error;
    const char* path = NULL;
    int retval = 0;

    path = GET_CHAR(args, "path");
    when_str_empty(path, exit);

    retval = amxo_parser_scan_mib_dir(nm_get_parser(), path);
    if(retval == 0) {
        status = amxd_status_ok;
    }

exit:
    return status;
}

amxd_status_t _registerSync(UNUSED amxd_object_t* object,
                            UNUSED amxd_function_t* func,
                            amxc_var_t* args,
                            UNUSED amxc_var_t* ret) {
    amxd_status_t status = amxd_status_invalid_function_argument;
    amxc_var_t* config = GET_ARG(args, "config");

    when_null(config, exit);
    when_false(amxc_var_type_of(config) == AMXC_VAR_ID_HTABLE, exit);

    amxp_sigmngr_deferred_call(&(nm_get_dm()->sigmngr), nm_populate, config, NULL);

    status = amxd_status_ok;

exit:
    return status;
}
