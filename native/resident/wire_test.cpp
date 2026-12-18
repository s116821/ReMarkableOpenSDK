#include "wire.h"
#include <QFile>
#include <cstdio>
#include <cstdlib>
using namespace remarkable::resident;
static unsigned checks=0;
static void need(bool value) {++checks;if(!value){std::fprintf(stderr,"wire check %u failed\n",checks);std::abort();}}
static QByteArray read(const QString &path) {QFile file(path);need(file.open(QIODevice::ReadOnly));return file.readAll();}
int main(int argc,char **argv) {
    need(argc==2);const QString root=QString::fromLocal8Bit(argv[1]);
    constexpr int vectorCount=35;
    for(int index=0;index<vectorCount;++index) {
        const auto stem=root+'/'+QStringLiteral("%1").arg(index,2,10,QChar('0'));
        const auto bytes=read(stem+".bin");const auto expectedHash=read(stem+".sha256");
        need(bytes.size()>4);auto frame=decode(bytes.mid(4));need(bool(frame));
        need(encode(*frame)==bytes);need(fingerprint(*frame)==expectedHash);
        need(frame->message==unsigned(index==0?0:index==1?1:(index<7||index==18||index==21||(index>=23&&index%2==1))?2:3));
        if(frame->message==2&&frame->kind>=3&&frame->kind<5) {
            auto changed=*frame;changed.target=changed.facts.page;need(!encode(changed).isEmpty());
            changed.target=changed.facts.order.front();need(encode(changed).isEmpty());
            changed.target=QByteArray(16,'x');need(encode(changed).isEmpty());
        }
        if(index==23) {
            need(frame->draft.before=="Title\n\n" && frame->draft.commit=="\n" && frame->draft.key==0x05000004);
            auto bad=*frame;bad.draft.commit=QByteArray(1,char(0xff));need(encode(bad).isEmpty());
        }
        if(index==24) {
            need(frame->draft.revision==7&&frame->draft.text.startsWith(QByteArray::fromHex("efbbbf")));
            auto bad=*frame;bad.draft.text=QByteArray(4097,'x');need(encode(bad).isEmpty());
        }
        if(index==29 || index==31) {
            need(frame->kind==(index==29 ? 12 : 13) && frame->facts.document==QByteArray::fromHex("0000000000000000000000000000000a"));
            need(frame->facts.page==QByteArray::fromHex("00000000000000000000000000000002"));
            need(frame->draft.before=="Title\n\n" && frame->draft.after=="Existing exchange" &&
                frame->draft.text==QByteArray::fromHex("e29c93"));
            auto bad=*frame;
            bad.draft.before=QByteArray(43615,'b');bad.draft.after="a";bad.draft.text=QByteArray(16384,'x');
            need(!encode(bad).isEmpty()); // Exact combined and span byte limits.
            bad.draft.after+="a";need(encode(bad).isEmpty());
            bad.draft.after.clear();bad.draft.text+="x";need(encode(bad).isEmpty());
            bad.draft.before.clear();bad.draft.text="answer";need(encode(bad).isEmpty());
            bad.draft.before="prefix";bad.draft.text.clear();need(encode(bad).isEmpty());
            bad.draft.text=QByteArray::fromHex("090ac2a0");need(encode(bad).isEmpty());
            bad.draft.text=QByteArray("x\0y",3);need(encode(bad).isEmpty());
            bad.draft.text="answer";bad.draft.after=QByteArray::fromHex("ff");need(encode(bad).isEmpty());
            bad.draft.after.clear();bad.facts.page=QByteArray(16,0);need(encode(bad).isEmpty());
        }
        if(index==30 || index==32) {
            need(frame->kind==(index==30 ? 15 : 16));
            need(frame->requestDigest==read(root+(index==30 ? "/29.sha256" : "/31.sha256")));
        }
        if(index==33) {
            const auto prefix=QByteArray::fromHex("c3a9").repeated(128)+"Q: ";
            const auto original=QByteArray::fromHex("636166c3a9f09f9982");
            need(frame->kind==14 && frame->facts.document==QByteArray::fromHex("0000000000000000000000000000000a"));
            need(frame->facts.page==QByteArray::fromHex("00000000000000000000000000000002"));
            need(frame->draft.key==0x05000004 && frame->draft.commit=="\n" && frame->draft.before=="Title\n\n");
            need(frame->draft.after==prefix+original+"\nA: 4");
            need(frame->draft.replaceStart==259 && frame->draft.replaceEnd==268);
            need(bytes.right(4)==QByteArray::fromHex("0103010c"));
            const auto refuse=[&](quint16 start,quint16 end) {
                auto bad=*frame;bad.draft.replaceStart=start;bad.draft.replaceEnd=end;
                need(encode(bad).isEmpty());
                auto payload=bytes.mid(4).chopped(4);
                detail::Writer range;range.number<quint16>(start);range.number<quint16>(end);
                need(!decode(payload+range.bytes));
            };
            refuse(0,268);   // No unchanged prefix in the suffix.
            refuse(259,259); // Empty replacement span.
            refuse(263,268); // Start inside é.
            refuse(259,267); // End inside the emoji.
            refuse(258,259); // Whitespace-only original.
        }
        if(index==34) {
            need(frame->kind==17 && frame->requestDigest==read(root+"/33.sha256"));
            need(frame->draft.id==QByteArray::fromHex("00000000000000000000000000000025"));
            need(frame->draft.revision==8 && frame->draft.text==QByteArray::fromHex("63616666c3a820e29895"));
        }
        for(qsizetype split=0;split<bytes.size();split+=bytes.size()>MaxFrame?65521:1) {
            Decoder decoder;auto first=decoder.feed(bytes.left(split));need(!first.error&&!first.frame&&first.consumed==split);
            auto second=decoder.feed(bytes.mid(split));need(!second.error&&bool(second.frame)&&second.consumed==bytes.size()-split);
            need(encode(*second.frame)==bytes);
            if(split>=4)need(!decode(bytes.mid(4,split-4)));
        }
        Decoder decoder;const auto joined=bytes+bytes;auto first=decoder.feed(joined);
        need(!first.error&&bool(first.frame)&&first.consumed==bytes.size());
        auto second=decoder.feed(joined.mid(first.consumed));need(!second.error&&bool(second.frame));
        need(!decode(bytes.mid(4)+'x'));
        auto nil=bytes.mid(4);nil.replace(102,16,QByteArray(16,0));need(!decode(nil));
        for(char revision : {char(1),char(2),char(3),char(5)}) {auto incompatible=bytes.mid(4);incompatible[5]=revision;need(!decode(incompatible));}
        decoder.close();need(decoder.feed(bytes).error);
    }
    for(quint32 size:{quint32(0),quint32(MaxCaptureFrame+1),quint32(0xffffffff)}) {
        detail::Writer writer;writer.number<quint32>(size);writer.bytes+=QByteArray(100000,'x');
        Decoder decoder;need(decoder.feed(writer.bytes).error);need(decoder.feed({}).error);
    }
    const auto capture=decode(read(root+"/19.bin").mid(4));need(bool(capture));
    need(capture->capture.png.size()>MaxFrame);
    for(int fault=0;fault<5;++fault) {
        auto changed=*capture;
        if(fault==0)changed.capture.png[70]^=1;
        if(fault==1)changed.capture.png.resize(MaxCapturePng+1);
        if(fault==2)changed.capture.after.order[0]=changed.capture.after.order[1];
        if(fault==3)changed.capture.procedure=2;
        if(fault==4)changed.capture.dprBits=0;
        need(encode(changed).isEmpty());
    }
    auto oversized=read(root+"/02.bin").mid(4);oversized.resize(MaxFrame+1);need(!decode(oversized));
    auto visual=decode(read(root+"/22.bin").mid(4));need(bool(visual));
    need(visual->facts.order.empty()&&visual->capture.after.order.empty()&&visual->capture.procedure==2);
    visual->capture.procedure=1;need(encode(*visual).isEmpty());
    std::printf("PASS: %d Rust/Qt vectors, %u checks\n",vectorCount,checks);
}
