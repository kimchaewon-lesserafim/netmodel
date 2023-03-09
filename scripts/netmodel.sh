#!/bin/sh
[ -f /etc/environment ] && source /etc/environment
ulimit -c ${ULIMIT_CONFIGURATION:-0}

case $1 in
    start|boot)
        netmodel -D
        ;;
    stop)
        if [ -f /var/run/netmodel.pid ]; then
            kill `cat /var/run/netmodel.pid`
        fi
        ;;
    debuginfo)
        ubus-cli "NetModel.?"
        ;;
    restart)
        $0 stop
        $0 start
        ;;
    log)
        echo "TODO log netmodel"
        ;;
    *)
        echo "Usage : $0 [start|boot|stop|debuginfo|log]"
        ;;
esac
