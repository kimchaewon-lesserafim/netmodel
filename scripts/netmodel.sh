#!/bin/sh /etc/rc.common

. /usr/lib/amx/scripts/amx_procd_init_functions.sh

START=START_ORDER
STOP=STOP_ORDER
USE_PROCD=1

name="netmodel"
PROG="/usr/bin/netmodel"
datamodel_root="NetModel"
PROG_OPTIONS=""

# These variables are used in the NetModel odl file
export own_uid=$(id -u)
export tr181_app_gid=$(id -g tr181_app)

start_service() {
    register_service ${name} ${PROG} ${PROG_OPTIONS}
}

stop_service() {
    deregister_service ${name}
}