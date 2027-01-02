#include <qinmo/net.h>
#include "app/Server.h"

int main()
{
    using namespace qinmo::net;

    InetAddr addr;
    addr.setIP("192.168.204.90");
    addr.setPort(7129);

    my::Server server(addr, 1);
    server.start();

    EventLoop::run();

    return 0;
}
