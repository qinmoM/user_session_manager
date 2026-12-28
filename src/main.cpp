#include <qinmo/net.h>
#include "service/Server.h"

int main()
{
    using namespace qinmo::net;

    EventLoop loop;
    InetAddr addr;
    addr.setIP("192.168.204.90");
    addr.setPort(7129);

    my::Server server(&loop, addr, 1);
    server.start();
    loop.loop();

    // std::string rand1 = my::get_rand_bytes(32);
    // std::string sha1 = my::sha256_t(rand1);
    // std::string token1 = my::base64url_encode_t(sha1);
    // std::string d1 = my::base64url_decode_t("07ilc0patpcuwdthfnumv__zxysxovyizjagmvaaqky");
    
    // std::string p2 = "12";
    // std::string token2 = my::base64url_encode_t(p2);
    // std::string d2 = my::base64url_decode_t(token2);
    
    // std::string p3 = "123";
    // std::string token3 = my::base64url_encode_t(p3);
    // std::string d3 = my::base64url_decode_t(token3);
    
    // std::string p4 = "1234";
    // std::string token4 = my::base64url_encode_t(p4);
    // std::string d4 = my::base64url_decode_t(token4);

    return 0;
}
