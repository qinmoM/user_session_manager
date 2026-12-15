#include <qinmo/net.h>
#include "service/Server.h"

int main()
{
    using namespace qinmo::net;

    EventLoop loop;
    InetAddr addr;
    addr.setIP("192.168.119.90");
    addr.setPort(7129);

    my::Server server(&loop, addr, 1);
    server.start();
    loop.loop();

    return 0;
}
