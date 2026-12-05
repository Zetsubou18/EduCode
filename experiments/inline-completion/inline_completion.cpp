#include "llama.h"
#include "llama-batch.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {
struct Job { uint64_t id = 0; std::string prefix, suffix; };
std::mutex jobsMutex;
std::condition_variable jobsChanged;
Job latestJob;
std::atomic<uint64_t> latestId{0};
std::atomic<bool> stopping{false};

std::string base64Decode(const std::string &value) {
    static int table[256]; static bool initialized = false;
    if (!initialized) { std::fill(std::begin(table), std::end(table), -1); const char *a="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; for (int i=0;i<64;++i)table[(unsigned char)a[i]]=i; initialized=true; }
    std::string out; int val=0,bits=-8;
    for (unsigned char c : value) { if (c=='=') break; if (table[c]<0) continue; val=(val<<6)+table[c]; bits+=6; if(bits>=0){out.push_back(char((val>>bits)&255));bits-=8;} }
    return out;
}
std::string base64Encode(const std::string &value) {
    static const char a[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out; int val=0,bits=-6;
    for(unsigned char c:value){val=(val<<8)+c;bits+=8;while(bits>=0){out.push_back(a[(val>>bits)&63]);bits-=6;}}
    if(bits>-6)out.push_back(a[((val<<8)>>(bits+8))&63]); while(out.size()%4)out.push_back('='); return out;
}
void respond(uint64_t id, char flag, const std::string &text={}) { std::cout<<id<<'\t'<<flag<<'\t'<<base64Encode(text)<<'\n'<<std::flush; }
std::vector<llama_token> tokenize(const llama_vocab *vocab, const std::string &text) {
    int count=-llama_tokenize(vocab,text.data(),text.size(),nullptr,0,true,true); std::vector<llama_token> result(std::max(0,count));
    if(count&&llama_tokenize(vocab,text.data(),text.size(),result.data(),result.size(),true,true)<0)result.clear(); return result;
}
std::string tokenPiece(const llama_vocab *vocab, llama_token token) { char buffer[512]; int size=llama_token_to_piece(vocab,token,buffer,sizeof(buffer),0,true); return size>0?std::string(buffer,size):std::string(); }
std::string findToken(const llama_vocab *vocab, const char *name) { for(llama_token i=0;i<llama_vocab_n_tokens(vocab);++i){const char *text=llama_vocab_get_text(vocab,i);if(text&&std::string(text)==name)return tokenPiece(vocab,i);}return {}; }
void setTokens(llama_batch_ext *batch,const llama_token *tokens,int32_t count,llama_pos start){llama_batch_ext_clear(batch);for(int32_t i=0;i<count;++i){int32_t index=llama_batch_ext_add_token(batch,0,tokens[i]);llama_pos position=start+i;llama_batch_ext_set_pos(batch,index,&position);}llama_batch_ext_set_output_logits(batch,count-1,true);}
void readJobs(){
    std::string line;
    while(std::getline(std::cin,line)){
        const auto first=line.find('\t'),second=first==std::string::npos?first:line.find('\t',first+1); if(first==std::string::npos||second==std::string::npos)continue;
        try { Job job; job.id=std::stoull(line.substr(0,first)); job.prefix=base64Decode(line.substr(first+1,second-first-1)); job.suffix=base64Decode(line.substr(second+1)); {std::lock_guard<std::mutex> lock(jobsMutex);latestJob=std::move(job);latestId=latestJob.id;} jobsChanged.notify_one(); } catch(...) {}
    }
    stopping=true;jobsChanged.notify_one();
}
}

int main(int argc,char **argv){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    if(argc<2)return 2;
    llama_log_set([](ggml_log_level,const char*,void*){},nullptr);llama_backend_init();
    auto params=llama_model_default_params();params.n_gpu_layers=0;llama_model *model=llama_model_load_from_file(argv[1],params);if(!model)return 3;
    const llama_vocab *vocab=llama_model_get_vocab(model);std::string pre=findToken(vocab,"<|fim_prefix|>"),suf=findToken(vocab,"<|fim_suffix|>"),mid=findToken(vocab,"<|fim_middle|>");
    if(pre.empty()||suf.empty()||mid.empty()){llama_model_free(model);llama_backend_free();return 4;}
    std::thread reader(readJobs);uint64_t handled=0;const auto cores=std::max(1u,std::thread::hardware_concurrency());const int threads=std::max(1u,std::min(3u,(cores+1)/2));
    while(!stopping){
        Job job;{std::unique_lock<std::mutex> lock(jobsMutex);jobsChanged.wait(lock,[&]{return stopping||latestJob.id!=handled;});if(stopping)break;job=latestJob;handled=job.id;}
        auto input=tokenize(vocab,pre+job.prefix+suf+job.suffix+mid);if(input.empty()){respond(job.id,'E',"Tokenization failed");continue;}
        llama_context_params cp=llama_context_default_params();cp.n_ctx=std::max<int>(1024,int(input.size())+80);cp.n_batch=std::max<int>(512,int(input.size()));cp.n_threads=threads;cp.n_threads_batch=threads;cp.no_perf=true;
        llama_context *ctx=llama_init_from_model(model,cp);if(!ctx){respond(job.id,'E',"Context allocation failed");continue;}
        llama_batch_ext *batch=llama_batch_ext_init(ctx);llama_sampler *sampler=llama_sampler_init_greedy();setTokens(batch,input.data(),input.size(),0);
        bool failed=llama_process(ctx,LLAMA_PROCESS_TYPE_DECODE,batch)!=0;
        for(int i=0;!failed&&i<32&&latestId==job.id;++i){llama_token token=llama_sampler_sample(sampler,ctx,-1);if(llama_vocab_is_eog(vocab,token))break;auto piece=tokenPiece(vocab,token);if(!piece.empty())respond(job.id,'C',piece);setTokens(batch,&token,1,input.size()+i);failed=llama_process(ctx,LLAMA_PROCESS_TYPE_DECODE,batch)!=0;}
        llama_batch_ext_free(batch);llama_sampler_free(sampler);llama_free(ctx);if(latestId==job.id)respond(job.id,failed?'E':'D',failed?"Inference failed":"");
    }
    if(reader.joinable())reader.join();llama_model_free(model);llama_backend_free();return 0;
}
