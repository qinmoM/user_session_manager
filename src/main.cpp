#include <qinmo/net.h>
#include "db/SqlitePool.h"
#include "service/Server.h"

int main()
{
    using namespace qinmo::net;
    using namespace qinmo::net::http;

    EventLoop loop;
    InetAddr addr;
    addr.setIP("192.168.139.90");
    addr.setPort(7129);

    my::Server server(&loop, addr, 1);
    server.start();
    loop.loop();

    return 0;
}
