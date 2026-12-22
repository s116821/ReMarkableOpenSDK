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
    constexpr int vectorCount=39;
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
        if(index==35 || index==37) {
            const auto kind=index==35 ? 17 : 18;
            need(frame->kind==kind && frame->facts.order.empty() &&
                frame->draft.replaceStart==0 && frame->draft.replaceEnd==0);
            auto ordinary=*frame;ordinary.kind=10;
            auto ordinaryBytes=encode(ordinary);
            need(ordinaryBytes.size()==bytes.size());
            ordinaryBytes[207]=char(kind); // Frame length plus fixed envelope.
            need(ordinaryBytes==bytes);
        }
        if(index==36 || index==38) {
            const auto requestDigest=read(root+(index==36 ? "/35.sha256" : "/37.sha256"));
            need(frame->kind==12 && frame->requestDigest==requestDigest);
            need(frame->draft.revision==7 && frame->draft.text.startsWith(QByteArray::fromHex("efbbbf")));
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
    for(int fault=0;fault<6;++fault) {
        auto changed=*capture;
        if(fault==0)changed.capture.png[70]^=1;
        if(fault==1)changed.capture.png.resize(MaxCapturePng+1);
        if(fault==2)changed.capture.after.order[0]=changed.capture.after.order[1];
        if(fault==3)changed.capture.procedure=2;
        if(fault==4)changed.capture.dprBits=0;
        if(fault==5)changed.capture.sha256.chop(1);
        need(encode(changed).isEmpty());
    }
    auto oversized=read(root+"/02.bin").mid(4);oversized.resize(MaxFrame+1);need(!decode(oversized));
    auto visual=decode(read(root+"/22.bin").mid(4));need(bool(visual));
    need(visual->facts.order.empty()&&visual->capture.after.order.empty()&&visual->capture.procedure==2);
    visual->capture.procedure=1;need(encode(*visual).isEmpty());
    const auto requestFixture=read(root+"/33.bin").mid(4);
    const auto replyFixture=read(root+"/34.bin").mid(4);
    auto inkRequest=decode(requestFixture);need(bool(inkRequest));
    auto inkReply=decode(replyFixture);need(bool(inkReply));
    // The fixed envelope through the message discriminator precedes each kind.
    constexpr qsizetype envelopeSize=203;
    inkRequest->kind=15;
    inkRequest->target=QByteArray::fromHex("00000000000000000000000000000001");
    inkRequest->inkRegion={257,514,30,40};
    const auto requestHeader=requestFixture.left(envelopeSize)+char(15);
    const auto requestIds=inkRequest->facts.document+inkRequest->facts.page+inkRequest->target;
    const auto requestPayload=requestHeader+requestIds+QByteArray::fromHex("01010202001e0028");
    const auto requestBytes=encode(*inkRequest);
    need(!requestBytes.isEmpty()&&requestBytes.mid(4)==requestPayload);
    const auto decodedInkRequest=decode(requestPayload);need(bool(decodedInkRequest));
    need(decodedInkRequest->target==inkRequest->target&&decodedInkRequest->inkRegion.y==514);
    need(!decode(requestHeader+inkRequest->facts.document+inkRequest->facts.page+
        inkRequest->facts.page+requestPayload.right(8)));
    inkRequest->target=inkRequest->facts.page;need(encode(*inkRequest).isEmpty());
    inkRequest->target=QByteArray(16,0);need(encode(*inkRequest).isEmpty());
    need(!decode(requestHeader+requestIds.left(32)+QByteArray(16,0)+requestPayload.right(8)));

    // The first line extends beyond the requested rectangle on the left.
    inkReply->kind=18;
    inkReply->requestDigest=fingerprint(*decodedInkRequest);
    inkReply->inkLines={{250,514,20,5},{1403,1871,1,1}};
    const auto replyHeader=replyFixture.left(envelopeSize)+inkReply->requestDigest+char(18);
    const auto replyPayload=replyHeader+QByteArray::fromHex("000200fa020200140005057b074f00010001");
    need(encode(*inkReply).mid(4)==replyPayload);
    const auto decodedInkReply=decode(replyPayload);need(bool(decodedInkReply));
    need(decodedInkReply->inkLines.size()==2&&decodedInkReply->inkLines[0].x==250);
    need(!decode(replyPayload.chopped(1)));
    need(!decode(replyPayload+'x'));
    need(!decode(replyHeader+QByteArray::fromHex("0201")+QByteArray(513*8,0)));
    inkReply->inkLines.assign(MaxInkLines,InkRect{0,0,1,1});
    need(!encode(*inkReply).isEmpty());
    inkReply->inkLines.push_back({0,0,1,1});need(encode(*inkReply).isEmpty());
    inkReply->inkLines.clear();need(encode(*inkReply).mid(4)==replyHeader+QByteArray(2,0));
    for(const auto &hex: {"0000000000000001","ffff000000020001","0000074f00010002"}) {
        const auto bad=QByteArray::fromHex(hex);
        need(!decode(requestHeader+requestIds+bad));
        need(!decode(replyHeader+QByteArray::fromHex("0001")+bad));
    }
    inkRequest->target=decodedInkRequest->target;
    inkRequest->inkRegion={65535,0,2,1};need(encode(*inkRequest).isEmpty());
    inkReply->inkLines={{0,1871,1,2}};need(encode(*inkReply).isEmpty());

    auto pendingRequest=decode(requestFixture);need(bool(pendingRequest));
    pendingRequest->kind=16;
    const auto pendingHeader=requestFixture.left(envelopeSize)+char(16);
    const auto pendingPayload=pendingHeader+pendingRequest->facts.document+pendingRequest->facts.page;
    need(encode(*pendingRequest).mid(4)==pendingPayload);
    const auto decodedPending=decode(pendingPayload);need(bool(decodedPending));
    need(decodedPending->facts.document==pendingRequest->facts.document&&
        decodedPending->facts.page==pendingRequest->facts.page&&decodedPending->facts.order.empty());
    need(!decode(pendingPayload+'x')&&!decode(pendingPayload.chopped(1)));
    const auto nilId=QByteArray(16,0);
    need(!decode(pendingHeader+nilId+pendingRequest->facts.page));
    need(!decode(pendingHeader+pendingRequest->facts.document+nilId));
    pendingRequest->facts.page=nilId;need(encode(*pendingRequest).isEmpty());

    auto pendingReply=decode(replyFixture);need(bool(pendingReply));
    pendingReply->kind=19;
    pendingReply->requestDigest=fingerprint(*decodedPending);
    const auto pendingReplyPayload=replyFixture.left(envelopeSize)+pendingReply->requestDigest+char(19);
    need(encode(*pendingReply).mid(4)==pendingReplyPayload);
    const auto decodedPendingReply=decode(pendingReplyPayload);need(bool(decodedPendingReply));
    need(decodedPendingReply->kind==19&&decodedPendingReply->requestDigest==pendingReply->requestDigest);
    need(!decode(pendingReplyPayload+'x')&&!decode(pendingReplyPayload.chopped(1)));
    std::printf("PASS: %d Rust/Qt vectors, %u checks\n",vectorCount,checks);
}
