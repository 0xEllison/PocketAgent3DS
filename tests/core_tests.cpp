#include "core.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <unistd.h>
using namespace pocket;
static int checks=0;
#define CHECK(x) do {++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}} while(0)
int main() {
    Config c;std::string url,error,body,reply;
    CHECK(endpointUrl(c,url,error)&&url=="https://api.openai.com/v1/chat/completions");
    c.url="https://example.org/custom/chat/completions///";
    CHECK(endpointUrl(c,url,error)&&url=="https://example.org/custom/chat/completions");
    c.url="https://example.org:8443/custom";c.url_mode="endpoint";
    CHECK(endpointUrl(c,url,error)&&url==c.url);
    c.url_mode="base";
    CHECK(endpointUrl(c,url,error)&&url==c.url+"/chat/completions");
    for(const auto& bad:{"http://example.org/v1","https://name:key@example.org/v1","https://x\r\nHost:evil", "https://x:99999/v1","https:///v1","https://x/v1?api_key=bad","https://x\\evil"}) {
        c.url=bad;CHECK(!endpointUrl(c,url,error));
    }
    c=Config{};CHECK(!validateConfig(c,true,error));
    c.api_key="test-only";CHECK(validateConfig(c,true,error));
    c.api_key="bad\r\nHeader:value";CHECK(!validateConfig(c,true,error));
    c.api_key="test-only";
    CHECK(validUtf8("中文🙂"));CHECK(!validUtf8(std::string("x\0y",3)));
    CHECK(utf16Length("中文🙂")==4);CHECK(utf16Length(std::string(4096,'x'))==4096);
    CHECK(!validUtf8("\xc0\xaf"));CHECK(!validUtf8("\xed\xa0\x80"));CHECK(!validUtf8("\xf4\x90\x80\x80"));
    auto wrapped=wrapText("你好ab\n世界",32);CHECK(wrapped.size()==3&&wrapped[0]=="你好"&&wrapped[1]=="ab"&&wrapped[2]=="世界");
    Config copy;CHECK(parseConfig(serializeConfig(c),copy,error)&&copy.api_key==c.api_key&&copy.model==c.model);
    CHECK(!parseConfig("{bad}",copy,error));CHECK(!parseConfig("{} trailing",copy,error));
    CHECK(!parseConfig("{\"timeout_seconds\":10.5}",copy,error));
    CHECK(!parseConfig("{\"custom_ca\":\"true\"}",copy,error));
    CHECK(!parseConfig("{\"api_key\":123}",copy,error));
    CHECK(!parseConfig("{\"timeout_seconds\":181}",copy,error));
    CHECK(!parseConfig("{\"model\":\"x\\u0000y\"}",copy,error));
    CHECK(parseConfig("{\"model\":\"x\\\\u0000y\"}",copy,error));
    History h={{"user","此前的问题"},{"assistant","此前的回答"}};
    CHECK(buildRequest(c,h,"你好\n\"测试\"",body,error));
    CHECK(body.find("\"stream\":false")!=std::string::npos&&body.find("test-only")==std::string::npos);
    c.max_tokens=0;CHECK(buildRequest(c,h,"你好",body,error)&&body.find("max_tokens")==std::string::npos);
    CHECK(!buildRequest(c,h,"   \n",body,error));CHECK(!buildRequest(c,h,std::string(MAX_PROMPT+1,'x'),body,error));
    CHECK(parseReply("{\"choices\":[{\"message\":{\"content\":\"\\u4f60\\u597d\\ud83d\\ude42\"}}]}",reply,error)&&reply=="你好🙂");
    CHECK(!parseReply("<html>bad gateway</html>",reply,error));
    CHECK(!parseReply("{\"choices\":[{\"message\":{\"content\":null,\"tool_calls\":[]}}]}",reply,error));
    CHECK(!parseReply("{\"choices\":[]}",reply,error));
    CHECK(!parseReply("{\"choices\":[{\"message\":{\"content\":\"x\\u0000y\"}}]}",reply,error));
    CHECK(parseReply("{\"choices\":[{\"message\":{\"content\":\"x\\\\u0000y\"}}]}",reply,error));
    CHECK(!parseReply("{\"choices\":{\"message\":{\"content\":\"wrong type\"}}}",reply,error));
    CHECK(!parseReply(std::string(MAX_BODY+1,'x'),reply,error));
    CHECK(!parseReply(std::string(40,'[')+"0"+std::string(40,']'),reply,error));
    for(int i=0;i<20;++i)commitExchange(h,"问题", "回答");
    CHECK(h.size()==MAX_MESSAGES&&h.front().role=="user"&&h.back().role=="assistant");
    commitExchange(h,std::string(MAX_PROMPT,'a'),std::string(MAX_REPLY,'b'));
    commitExchange(h,std::string(MAX_PROMPT,'a'),std::string(MAX_REPLY,'b'));
    CHECK(h.size()==2);
    char dir[]="/tmp/pocketagent-test-XXXXXX";CHECK(mkdtemp(dir)!=nullptr);
    std::string path=std::string(dir)+"/config.json";
    CHECK(saveConfig(path,c,error));CHECK(loadConfig(path,copy,error)&&copy.max_tokens==0);
    c.model="another-model";CHECK(saveConfig(path,c,error));CHECK(loadConfig(path,copy,error)&&copy.model==c.model);
    CHECK(std::rename(path.c_str(),(path+".bak").c_str())==0);
    CHECK(loadConfig(path,copy,error)&&copy.model==c.model&&!error.empty());
    CHECK(saveConfig(path,c,error));
    CHECK(!saveConfig(std::string(dir)+"/missing/config.json",c,error));
    std::string data;CHECK(!readFile(path,2,data));
    std::remove(path.c_str());std::remove((path+".bak").c_str());rmdir(dir);
    std::printf("core: %d checks passed\n",checks);return 0;
}
