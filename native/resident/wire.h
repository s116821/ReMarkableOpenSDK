#pragma once
// SDK resident protocol v4. Parsed values are peer assertions, not native leases.
#include "reader_order_limits.h"
#include <QByteArray>
#include <QCryptographicHash>
#include <QSet>
#include <QStringDecoder>
#include <QtEndian>
#include <cstdint>
#include <optional>
#include <vector>
#include <cmath>
#include <cstring>

namespace remarkable::resident {
constexpr qsizetype MaxFrame = 65536;
constexpr qsizetype MaxCapturePng = 1048576, MaxCaptureFrame = MaxCapturePng + MaxFrame;
constexpr std::size_t MaxPages = 2048;
constexpr std::size_t MaxCapturePages = reader_order::captureLimit(reader_order::Profile::Editor);
constexpr std::size_t MaxInkLines = 512;
using Id = QByteArray; // Exactly sixteen nonzero bytes, validated on the wire.
inline bool validId(const Id &id) { return id.size()==16 && id!=QByteArray(16,0); }
struct Facts {
    Id document,page;
    std::vector<Id> order;
};
struct Capture {
    Facts after;
    quint32 width=0,height=0;
    quint64 dprBits=0;
    quint8 procedure=1;
    QByteArray sha256,png;
};
struct DraftPayload {
    Id id;
    quint32 key=0, revision=0;
    QByteArray commit,before,after,text;
    bool retained=false;
    quint16 replaceStart=0, replaceEnd=0; // UTF-8 byte range inside after (request 14).
};
struct InkRect {
    quint16 x=0,y=0,width=0,height=0;
};
inline bool validInkRect(const InkRect &rect) {
    return rect.width && rect.height &&
        quint32(rect.x)+rect.width<=1404 && quint32(rect.y)+rect.height<=1872;
}
struct Frame {
    // Exact wire runtime: three digests, boot UUID, PID, start ticks, activation UUID.
    QByteArray runtime;
    Id client,server,operation;
    quint64 sequence=0;
    unsigned char message=0; // Hello, Ready, Request, Response.
    unsigned char kind=0; // Command or reply kind, depending on message.
    QByteArray requestDigest;
    Facts facts;
    Capture capture;
    Id target;
    bool targetPresent=false;
    unsigned char rejection=0;
    DraftPayload draft;
    InkRect inkRegion;
    std::vector<InkRect> inkLines;
};
inline bool validFacts(const Facts &facts) {
    if(!validId(facts.document)||!validId(facts.page)||facts.order.empty()||facts.order.size()>MaxPages)return false;
    QSet<Id> seen;
    for(const auto &id:facts.order)if(!validId(id)||seen.contains(id))return false;else seen.insert(id);
    return seen.contains(facts.page);
}
inline bool validSelection(const Facts &facts,const Id &target) {
    if(!validFacts(facts)||!validId(target))return false;
    for(std::size_t n=0;n<facts.order.size();++n)if(facts.order[n]==facts.page)
        return target==facts.page||(n+1<facts.order.size()&&facts.order[n+1]==target);
    return false;
}
// Wire envelope validation only; the Rust consumer additionally performs a
// bounded full PNG decode before exposing HistoricalCapture. Native producers
// supply their private, successfully encoded image after final joined admission.
inline bool validImage(const Capture &c,quint8 procedure) {
    double dpr=0;static_assert(sizeof dpr==sizeof c.dprBits);std::memcpy(&dpr,&c.dprBits,sizeof dpr);
    if(!c.width||!c.height||
       c.width>1872||c.height>1872||quint64(c.width)*c.height>2628288||!std::isfinite(dpr)||dpr<=0||
       c.procedure!=procedure||c.sha256.size()!=32||c.png.size()<45||c.png.size()>MaxCapturePng)return false;
    const auto *p=reinterpret_cast<const uchar*>(c.png.constData());
    return c.png.left(8)==QByteArray("\x89PNG\r\n\x1a\n",8)&&qFromBigEndian<quint32>(p+8)==13&&
        c.png.mid(12,4)=="IHDR"&&qFromBigEndian<quint32>(p+16)==c.width&&qFromBigEndian<quint32>(p+20)==c.height&&
        QCryptographicHash::hash(c.png,QCryptographicHash::Sha256)==c.sha256;
}
inline bool validCapturePages(const Facts &before,const Capture &c) {
    return validFacts(before)&&before.order.size()<=MaxCapturePages&&before.document==c.after.document&&
        before.page==c.after.page&&before.order==c.after.order;
}
inline bool validCapture(const Facts &before,const Capture &c) {
    return validCapturePages(before,c)&&validImage(c,1);
}
namespace detail {
constexpr qsizetype MaxDraftCommit = 32, MaxDraftContext = 60000, MaxDraftText = 4096;
constexpr qsizetype MaxSpanText = 16384;
constexpr quint32 MaxDraftInteger = 0x7fffffff;

inline bool validDraftUtf8(const QByteArray &bytes, bool requireNonblank = false) {
    if(bytes.contains('\0'))return false;
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::ConvertInitialBom);
    const QString text=decoder(bytes);
    return !decoder.hasError()&&text.toUtf8()==bytes&&(!requireNonblank||!text.trimmed().isEmpty());
}

class Reader {
    const QByteArray &bytes_;
    qsizetype offset_=0;
public:
    bool good=true;
    explicit Reader(const QByteArray &bytes):bytes_(bytes) {}
    QByteArray take(qsizetype n) {
        if(!good||n<0||n>bytes_.size()-offset_) {good=false;return {};}
        const auto value=bytes_.mid(offset_,n);offset_+=n;return value;
    }
    template<class T>T number() {
        const auto bytes=take(sizeof(T));
        return good?qFromBigEndian<T>(reinterpret_cast<const uchar*>(bytes.constData())):T{};
    }
    Id id(){auto value=take(16);if(!validId(value))good=false;return value;}
    InkRect inkRect() {
        const InkRect rect{number<quint16>(),number<quint16>(),number<quint16>(),number<quint16>()};
        if(!validInkRect(rect))good=false;
        return rect;
    }
    QByteArray draftString(qsizetype limit) {
        const auto size=number<quint16>();
        if(size>limit){good=false;return {};}
        return take(size);
    }
    std::vector<Id> order() {
        const auto count=number<quint16>();std::vector<Id> result;
        if(!count||count>MaxPages||qsizetype(count)>remaining()/16) {good=false;return result;}
        result.reserve(count);QSet<Id> seen;
        for(unsigned n=0;n<count&&good;++n){auto value=id();if(seen.contains(value))good=false;seen.insert(value);result.push_back(value);}
        return result;
    }
    Facts facts() {
        Facts result;result.document=id();result.page=id();result.order=order();
        if(!validFacts(result))good=false;
        return result;
    }
    qsizetype remaining()const{return bytes_.size()-offset_;}
};
class Writer {
public:
    QByteArray bytes;
    template<class T>void number(T value) {
        const auto offset=bytes.size();bytes.resize(offset+sizeof(T));
        qToBigEndian<T>(value,reinterpret_cast<uchar*>(bytes.data()+offset));
    }
    void order(const std::vector<Id> &ids){number<quint16>(quint16(ids.size()));for(const auto &id:ids)bytes+=id;}
    void facts(const Facts &value){bytes+=value.document;bytes+=value.page;order(value.order);}
    void draftString(const QByteArray &value){number<quint16>(quint16(value.size()));bytes+=value;}
    void inkRect(const InkRect &rect) {
        number<quint16>(rect.x);
        number<quint16>(rect.y);
        number<quint16>(rect.width);
        number<quint16>(rect.height);
    }
};
}
inline std::optional<Frame> decode(const QByteArray &payload) {
    if(payload.size()>MaxCaptureFrame)return {};
    detail::Reader r(payload);Frame f;
    if(r.take(4)!="RSDK"||r.number<quint16>()!=4)return {};
    f.runtime=r.take(140);
    if(f.runtime.size()!=140)return {};
    for(int offset:{0,32,64})if(f.runtime.mid(offset,32)==QByteArray(32,0))return {};
    if(!validId(f.runtime.mid(96,16))||!validId(f.runtime.mid(124,16))||
       qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(f.runtime.constData()+112))==0||
       qFromBigEndian<quint64>(reinterpret_cast<const uchar*>(f.runtime.constData()+116))==0)return {};
    f.client=r.id();f.server=r.take(16);f.sequence=r.number<quint64>();f.operation=r.id();f.message=r.number<quint8>();
    if(f.message>3 || ((f.message<2)!=(f.sequence==0)) ||
       (f.message==0?f.server!=QByteArray(16,0):!validId(f.server)))return {};
    if(f.message==2) {
        f.kind=r.number<quint8>();
        if(f.kind==10||f.kind==14||f.kind==17||f.kind==18) {
            f.facts.document=r.id();
            f.facts.page=r.id();
            f.draft.key=r.number<quint32>();
            if(f.draft.key>detail::MaxDraftInteger)return {};
            f.draft.commit=r.draftString(detail::MaxDraftCommit);
            f.draft.before=r.draftString(detail::MaxDraftContext);
            f.draft.after=r.draftString(detail::MaxDraftContext-f.draft.before.size());
            if(!r.good||(!f.draft.key&&f.draft.commit.isEmpty())||f.draft.before.isEmpty()||
               !detail::validDraftUtf8(f.draft.commit)||!detail::validDraftUtf8(f.draft.before)||
               !detail::validDraftUtf8(f.draft.after))return {};
            if(f.kind==14) {
                auto &d=f.draft;
                d.replaceStart=r.number<quint16>();
                d.replaceEnd=r.number<quint16>();
                if(!r.good||!d.replaceStart||d.replaceStart>=d.replaceEnd||d.replaceEnd>d.after.size()||
                   !detail::validDraftUtf8(d.after.mid(d.replaceStart,d.replaceEnd-d.replaceStart),true))return {};
            }
        } else if(f.kind==11) {
            f.draft.id=r.id();
            const auto retained=r.number<quint8>();
            if(retained>1)return {};
            f.draft.retained=retained==1;
        } else if(f.kind==12||f.kind==13) {
            f.facts.document=r.id();
            f.facts.page=r.id();
            auto &d=f.draft;
            d.before=r.draftString(detail::MaxDraftContext);
            d.after=r.draftString(detail::MaxDraftContext-d.before.size());
            d.text=r.draftString(qMin(detail::MaxSpanText,
                detail::MaxDraftContext-d.before.size()-d.after.size()));
            if(!r.good||d.before.isEmpty()||!detail::validDraftUtf8(d.before)||
               !detail::validDraftUtf8(d.after)||!detail::validDraftUtf8(d.text,true))return {};
        } else if(f.kind==15) {
            f.facts.document=r.id();
            f.facts.page=r.id();
            f.target=r.id();
            f.inkRegion=r.inkRect();
            if(f.facts.page==f.target)return {};
        } else if(f.kind==16) {
            f.facts.document=r.id();
            f.facts.page=r.id();
        } else {
#ifdef RSDK_DEVELOPMENT_ORDINARY_CLOSE_V1
#ifdef RSDK_DEVELOPMENT_FIXTURE_REOPEN_V1
        if(f.kind>9)return {};
        if(f.kind==9){f.facts=r.facts();if(f.facts.order.size()>16)return {};}
        else
#else
        if(f.kind>8)return {};
#endif
        if(f.kind==7){f.facts=r.facts();if(f.facts.order.size()>16)return {};}
        else if(f.kind==8){}
        else
#else
        if(f.kind>6)return {};
#endif
        if(f.kind==5) {f.facts=r.facts();if(f.facts.order.size()>MaxCapturePages)return {};}
        else if(f.kind&&f.kind!=6) {
            f.facts=r.facts();f.target=r.id();
            if(f.kind<=2){for(const auto &id:f.facts.order)if(id==f.target)return {};}
            else if(!validSelection(f.facts,f.target))return {};
            if(f.kind==1&&f.facts.order.size()==MaxPages)return {};
        }
        }
    } else if(f.message==3) {
        f.requestDigest=r.take(32);f.kind=r.number<quint8>();
        if(f.kind>19)return {};
        if(f.kind<12) {
#ifdef RSDK_DEVELOPMENT_ORDINARY_CLOSE_V1
#ifdef RSDK_DEVELOPMENT_FIXTURE_REOPEN_V1
        if(f.kind>11)return {};
#else
        if(f.kind>10)return {};
#endif
#else
        if(f.kind>8)return {};
#endif
        }
        if(f.kind==7||f.kind==8) {
            auto &c=f.capture;
            if(f.kind==7){f.facts=r.facts();c.after=r.facts();}
            c.width=r.number<quint32>();c.height=r.number<quint32>();c.dprBits=r.number<quint64>();
            c.procedure=r.number<quint8>();c.sha256=r.take(32);
            const auto count=r.number<quint32>();if(count>quint32(MaxCapturePng)||qsizetype(count)!=r.remaining())return {};
            c.png=r.take(count);if(f.kind==7?!validCapture(f.facts,c):!validImage(c,2))return {};
        } else if(f.kind==0||f.kind==5)f.facts=r.facts();
        else if(f.kind==1) {
            f.facts.document=r.id();f.target=r.id();f.facts.page=f.target;f.facts.order=r.order();
            if(!validFacts(f.facts))return {};
        } else if(f.kind==2||f.kind==6) {
            f.facts=r.facts();const auto present=r.number<quint8>();if(present>1)return {};f.targetPresent=present;
        } else if(f.kind==3) {f.rejection=r.number<quint8>();if(f.rejection>4)return {};}
        else if(f.kind==18) {
            const auto count=r.number<quint16>();
            if(!r.good||count>MaxInkLines||r.remaining()!=qsizetype(count)*8)return {};
            f.inkLines.reserve(count);
            for(unsigned n=0;n<count&&r.good;++n)f.inkLines.push_back(r.inkRect());
        }
        else if(f.kind==12||f.kind==17) {
            f.draft.id=r.id();
            f.draft.revision=r.number<quint32>();
            if(f.draft.revision>detail::MaxDraftInteger)return {};
            f.draft.text=r.draftString(detail::MaxDraftText);
            if(!r.good||!detail::validDraftUtf8(f.draft.text,true))return {};
        }
    }
    if(!r.good||r.remaining()||(payload.size()>MaxFrame&&!(f.message==3&&(f.kind==7||f.kind==8))))return {};
    return f;
}
inline QByteArray encode(const Frame &f) {
    // Reject oversized fields before appending any caller-controlled collection.
    if(f.runtime.size()!=140||f.client.size()!=16||f.server.size()!=16||f.operation.size()!=16||
       f.facts.order.size()>MaxPages||f.capture.png.size()>MaxCapturePng)return {};
    if(f.message==2&&f.kind==5&&f.facts.order.size()>MaxCapturePages)return {};
    if((f.message==2&&f.kind&&f.kind<10&&f.kind!=6&&f.kind!=8)||(f.message==3&&(f.kind<3||f.kind==5||f.kind==6))) {
        if(!validFacts(f.facts))return {};
    }
    if(((f.message==2&&f.kind&&f.kind<5)||(f.message==3&&f.kind==1))&&!validId(f.target))return {};
    // Bound both page tables and the fixed-width digest before appending them.
    // The mandatory decode below validates the image and hashes the encoded PNG.
    if(f.message==3&&(f.kind==7||f.kind==8)) {
        if(f.capture.sha256.size()!=32)return {};
        if(f.kind==7&&!validCapturePages(f.facts,f.capture))return {};
    }
    detail::Writer w;w.bytes="RSDK";w.number<quint16>(4);w.bytes+=f.runtime;
    w.bytes+=f.client;w.bytes+=f.server;w.number<quint64>(f.sequence);w.bytes+=f.operation;w.number<quint8>(f.message);
    if(f.message==2) {
        w.number<quint8>(f.kind);
        if(f.kind==10||f.kind==14||f.kind==17||f.kind==18) {
            const auto &d=f.draft;
            if(!validId(f.facts.document)||!validId(f.facts.page)||
               d.commit.size()>detail::MaxDraftCommit||d.before.size()>detail::MaxDraftContext||
               d.after.size()>detail::MaxDraftContext-d.before.size())return {};
            w.bytes+=f.facts.document;
            w.bytes+=f.facts.page;
            w.number<quint32>(d.key);
            w.draftString(d.commit);
            w.draftString(d.before);
            w.draftString(d.after);
            if(f.kind==14) {
                w.number<quint16>(d.replaceStart);
                w.number<quint16>(d.replaceEnd);
            }
        } else if(f.kind==11) {
            if(!validId(f.draft.id))return {};
            w.bytes+=f.draft.id;
            w.number<quint8>(f.draft.retained?1:0);
        } else if(f.kind==12||f.kind==13) {
            const auto &d=f.draft;
            if(!validId(f.facts.document)||!validId(f.facts.page)||
               d.before.size()>detail::MaxDraftContext||
               d.after.size()>detail::MaxDraftContext-d.before.size()||
               d.text.size()>detail::MaxSpanText||
               d.text.size()>detail::MaxDraftContext-d.before.size()-d.after.size())return {};
            w.bytes+=f.facts.document;
            w.bytes+=f.facts.page;
            w.draftString(d.before);
            w.draftString(d.after);
            w.draftString(d.text);
        } else if(f.kind==15) {
            if(!validId(f.facts.document)||!validId(f.facts.page)||!validId(f.target)||
               f.facts.page==f.target||!validInkRect(f.inkRegion))return {};
            w.bytes+=f.facts.document;
            w.bytes+=f.facts.page;
            w.bytes+=f.target;
            w.inkRect(f.inkRegion);
        } else if(f.kind==16) {
            if(!validId(f.facts.document)||!validId(f.facts.page))return {};
            w.bytes+=f.facts.document;
            w.bytes+=f.facts.page;
        } else if(f.kind&&f.kind<10&&f.kind!=6&&f.kind!=8){w.facts(f.facts);if(f.kind!=5&&f.kind!=7&&f.kind!=9)w.bytes+=f.target;}
    } else if(f.message==3) {
        if(f.requestDigest.size()!=32)return {};
        w.bytes+=f.requestDigest;w.number<quint8>(f.kind);
        if(f.kind==7||f.kind==8) {
            const auto &c=f.capture;
            if(f.kind==7){w.facts(f.facts);w.facts(c.after);}
            w.number<quint32>(c.width);w.number<quint32>(c.height);w.number<quint64>(c.dprBits);
            w.number<quint8>(c.procedure);w.bytes+=c.sha256;w.number<quint32>(quint32(c.png.size()));w.bytes+=c.png;
        } else if(f.kind==0||f.kind==5)w.facts(f.facts);
        else if(f.kind==1){w.bytes+=f.facts.document;w.bytes+=f.target;w.order(f.facts.order);}
        else if(f.kind==2||f.kind==6){w.facts(f.facts);w.number<quint8>(f.targetPresent?1:0);}
        else if(f.kind==3)w.number<quint8>(f.rejection);
        else if(f.kind==18) {
            if(f.inkLines.size()>MaxInkLines)return {};
            w.number<quint16>(quint16(f.inkLines.size()));
            for(const auto &rect:f.inkLines) {
                if(!validInkRect(rect))return {};
                w.inkRect(rect);
            }
        }
        else if(f.kind==12||f.kind==17) {
            if(!validId(f.draft.id)||f.draft.text.size()>detail::MaxDraftText)return {};
            w.bytes+=f.draft.id;
            w.number<quint32>(f.draft.revision);
            w.draftString(f.draft.text);
        }
    }
    if(!decode(w.bytes))return {};
    detail::Writer framed;framed.number<quint32>(quint32(w.bytes.size()));framed.bytes+=w.bytes;return framed.bytes;
}
inline QByteArray fingerprint(const Frame &frame) {
    const auto bytes=encode(frame);return bytes.isEmpty()?QByteArray{}:QCryptographicHash::hash(bytes,QCryptographicHash::Sha256);
}
// One frame at a time; caller keeps unconsumed bytes. Errors permanently poison.
class Decoder {
    QByteArray bytes_;
    bool poisoned_=false;
public:
    struct Feed {qsizetype consumed=0;std::optional<Frame> frame;bool error=false;};
    Feed feed(const QByteArray &input) {
        Feed result;
        auto fail=[&] {poisoned_=true;bytes_.clear();result.error=true;return result;};
        if(poisoned_)return fail();
        if(bytes_.size()<4) {
            const auto count=qMin(qsizetype(4)-bytes_.size(),input.size());bytes_+=input.left(count);result.consumed+=count;
            if(bytes_.size()<4)return result;
        }
        const auto size=qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(bytes_.constData()));
        if(!size||size>MaxCaptureFrame)return fail();
        const auto count=qMin(qsizetype(size)+4-bytes_.size(),input.size()-result.consumed);
        bytes_+=input.mid(result.consumed,count);result.consumed+=count;
        if(bytes_.size()!=qsizetype(size)+4)return result;
        result.frame=decode(bytes_.mid(4));if(!result.frame)return fail();bytes_.clear();return result;
    }
    bool idle()const{return !poisoned_&&bytes_.isEmpty();}
    void close(){poisoned_=true;bytes_.clear();}
};
}
