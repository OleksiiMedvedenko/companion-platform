#define KOKO_EXPRESSION_PREVIEW 1
#define KOKO_EXPRESSION_LONG 1
#define main h212_test_main
#include "expression_client_test.cpp"
#undef main
std::string longer(std::string_view pose,unsigned seq=4) {
    auto s=expression(pose,seq);
    s.replace(s.find("1890"),4,"4890");
    s.replace(s.find("2000"),4,"5000");
    return s;
}
int main() {
    GatewayDecoder decoder;GatewayFrame frame;WireOutput out;
    for(const auto& e:expressionEntries) {
        assert(decoder.read(longer(e.name),frame)&&frame.longExpression&&frame.remaining==4890&&frame.pose==e.pose);
        assert(!decoder.read(expression(e.name),frame));
        DeviceClient client;Screen screen;ready(client,screen,out);
        assert(client.receive(longer(e.name),50,std::ref(screen),out));
        assert(client.poll([]{return 60u;},std::ref(screen),out));
        assert(out.text().find("applied")!=std::string_view::npos);
        assert(client.displayRemaining(2060)==2840);
        // Keep the heartbeat lease while the admitted display remains visible.
        assert(client.heartbeat(2100,2100,100,100,out));
        assert(client.receive(envelope("gateway.heartbeat",5)+",\"anchorSeq\":5}",2110,std::ref(screen),out));
        assert(client.poll([]{return 4500u;},std::ref(screen),out)&&screen.pose==e.pose);
        assert(client.displayRemaining(4500)==400);
        assert(client.poll([]{return 4900u;},std::ref(screen),out)&&screen.pose==Expression::neutral);
    }
    DisplayWindow w;w.authorize(0,true);
    assert(!w.offer(100,0,5000,0,Expression::happy)); // old reaction
    assert(!w.offer(100,0,3010,0,Expression::happy,true));
    assert(!w.offer(100,0,5100,0,Expression::happy,true));
    assert(!w.offer(1000,0,4000,0,Expression::happy,true)); // combined age >= 2 s
    assert(w.offer(1001,1000,4990,0,Expression::happy,true));
    Expression p{};assert(!w.beginFrame(2980,p)); // admission expired before render
    w.authorize(0,true);assert(w.offer(3000,3000,5000,0,Expression::happy,true));
    assert(w.beginFrame(3001,p));w.authorize(1,false);assert(!w.visible(3002));
    {
        DeviceClient c;Screen s;ready(c,s,out);
        assert(c.receive(longer("affection"),50,std::ref(s),out));
        assert(c.poll([]{return 60u;},std::ref(s),out));
        assert(c.receive(control(5,2,1,false),100,std::ref(s),out)&&s.pose==Expression::neutral);
        assert(!c.displayRemaining(101));
    }
    std::cout<<"PASS 12 H213 commands, long display deadline, fresh admission, Stop, legacy rejection\n";
    return 0;
}
