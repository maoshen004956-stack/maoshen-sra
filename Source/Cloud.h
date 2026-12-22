// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_core/juce_core.h>
#include "MidiSong.h"
#include <CommonCrypto/CommonDigest.h>
#include <sys/stat.h>

namespace jam::cloud {
using namespace juce;
inline String hash(const MemoryBlock& bytes) {
    unsigned char out[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(bytes.getData(),(CC_LONG)bytes.getSize(),out);
    return String::toHexString(out,sizeof(out),0).toLowerCase();
}
inline bool validKey(String key) {
    return key.length()==64 && key.containsOnly("0123456789abcdef");
}
inline File keyFile(File home){return home.getChildFile("online.key");}
inline String keyFor(File home){
    auto f=keyFile(home);
    if(!f.existsAsFile() || f.getSize()>128)return {};
    auto k=f.loadFileAsString().trim();
    return validKey(k)?k:String();
}
inline bool storeKey(File home,String key) {
    if(!validKey(key))return false;
    TemporaryFile file(keyFile(home));
    auto f=file.getFile();
    return f.create().wasOk() && chmod(f.getFullPathName().toRawUTF8(),0600)==0 &&
           f.appendText(key) && file.overwriteTargetFileWithTemporary();
}
inline var request(std::initializer_list<std::pair<Identifier,var>> fields){
    auto* object=new DynamicObject;
    for(auto& p:fields)object->setProperty(p.first,p.second);
    return var(object);
}
inline int post(const String& key,bool fetch,var args,MemoryBlock& body) {
    if(!validKey(key))return 401;
    auto url=URL(String("https://music.lbiya.cn/maojam/v1/")+(fetch?"fetch":"browse"))
        .withPOSTData(JSON::toString(args,true));
    int status=0;
    auto stream=url.createInputStream(URL::InputStreamOptions(URL::ParameterHandling::inAddress)
        .withStatusCode(&status).withConnectionTimeoutMs(15000).withNumRedirectsToFollow(0)
        .withHttpRequestCmd("POST").withExtraHeaders("Content-Type: application/json\r\nAuthorization: Bearer "+key+"\r\n"));
    if(status!=200)return status;
    if(!stream)return 0;
    int limit=fetch?int(MidiSong::maxBytes):256*1024;
    stream->readIntoMemoryBlock(body,limit+1);
    return body.getSize()>0 && body.getSize()<=size_t(limit)?200:502;
}
inline int browse(File home,var args,var& output){
    MemoryBlock bytes;
    int code=post(keyFor(home),false,args,bytes);
    if(code!=200)return code;
    auto v=JSON::parse(String::fromUTF8((const char*)bytes.getData(),int(bytes.getSize())));
    if(!v["items"].isArray() || v["items"].size()>30 || (!v["total"].isInt() && !v["total"].isInt64()))return 502;
    output=v;return 200;
}
inline File cachedFile(File home,const var& item) {
    auto title=File::createLegalFileName(item["title"].toString()).trim().substring(0,52);
    return home.getChildFile("Songs").getChildFile(String("M")+String(int(item["id"])).paddedLeft('0',6)+" "+title+".mid");
}
// Reuse local data without a network call. Only make a new song visible after
// verifying length, SHA-256 and the same MIDI parser used by the audio engine.
inline int fetch(File home,const var& item,File& out) {
    auto f=cachedFile(home,item);
    const auto size=int(item["bytes"]);const auto sha=item["sha"].toString();
    if(size<14 || size>int(MidiSong::maxBytes) || !validKey(sha))return 502;
    MemoryBlock data;
    // Preserve any user-imported file with a colliding name.
    if(f.existsAsFile()) {
        for(auto candidate:f.getParentDirectory().findChildFiles(File::findFiles,false,f.getFileName().substring(0,7)+" *.mid")){
            data.reset();
            if(candidate.getSize()==size && candidate.loadFileAsData(data) && hash(data)==sha){
                out=candidate;return 200;
            }
        }
    }
    data.reset();
    int status=post(keyFor(home),true,request({{"id",item["id"]},{"ticket",item["ticket"]}}),data);
    if(status!=200)return status;
    if(data.getSize()!=size_t(size) || hash(data)!=sha)return 502;
    MidiSong check;
    if(MidiSong::read(data.getData(),data.getSize(),check)!=MidiSong::Error::none)return 422;
    if(f.getParentDirectory().createDirectory().failed())return 507;
    if(f.existsAsFile())f=f.getNonexistentSibling();
    TemporaryFile tmp(f);
    if(!tmp.getFile().replaceWithData(data.getData(),data.getSize()) || !tmp.overwriteTargetFileWithTemporary())return 507;
    out=f;return 200;
}
}
