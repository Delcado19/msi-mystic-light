#include "HardwareArtwork.h"
#include <QRegularExpression>
#include <QSet>
#include "ComponentDraft.h"
#include <QHash>
#include "HardwareIdentity.h"
#include <QPainter>
#include <QSvgRenderer>
#include <QMap>
#include <QSharedPointer>
#include <QPixmapCache>
#include <QPixmap>
#include <QLineF>
#include <QtMath>
#include <cmath>
#include <algorithm>
#include <set>
#include <limits>

static void initializeHardwareArtwork()
{
    static const bool initialized=[] { Q_INIT_RESOURCE(hardware); return true; }();
    Q_UNUSED(initialized);
}

QString hardwareArtworkCategory(const ComponentDefinition& component)
{
    const auto identity=component.id+" "+component.name;
    if(identity.contains("strimer",Qt::CaseInsensitive) || identity.contains("strimmer",Qt::CaseInsensitive))return "Cables";
    const auto category=hardwareCategory(component);
    // Only parts that can physically be a bar of LEDs draw a straight row as a strip (Case lighting, PSU
    // shrouds ... were filed under Strips before 2026-11-28). A water block, case or cooler never becomes a strip
    // (owner report 2026-11-28: the Corsair GPU water block was drawn as one).
    static const QSet<QString> stripLike{"Fans","Case lighting","PSU shrouds","GPU holders","Light towers","Other"};
    if(category=="Strimers")return "Cables"; // also when only the chosen category says so (CodeRabbit PR #10)
    if(!stripLike.contains(category))return category;
    QVector<QPointF> points;
    for(int i=0;i<component.positions.size();++i)
        if(!component.nonPhysicalSlots.contains(component.mapping.value(i)))points.append(component.positions[i]);
    if(points.size()<3)return category;
    // Bent into another shape these are still strips (owner report 2026-12-01: the NV5 strip became the generic
    // symbol); only a fan or a part of no known kind has to be straight.
    if(category!="Fans" && category!="Other")return "Strips";
    const auto start=points.first();QPointF axis;
    for(const auto& point:points)if(QPointF::dotProduct(point-start,point-start)>QPointF::dotProduct(axis,axis))axis=point-start;
    const double length=std::hypot(axis.x(),axis.y());
    if(length<.001)return category;
    // A custom fan instance may have been arranged as a strip; never expand a line into a square housing.
    for(const auto& point:points)if(std::abs(axis.x()*(point.y()-start.y())-axis.y()*(point.x()-start.x()))>length*.001)return category;
    return "Strips";
}

// A strip that is no horizontal or vertical row; one straight photo or drawing cannot show it.
static bool bentStrip(const ComponentDefinition& component)
{
    if(hardwareArtworkCategory(component)!="Strips")return false;
    const auto body=hardwareBodyBounds(component); // the LEDs and .15 around them
    return std::min(body.width(),body.height())>.3+kStripTile;
}

QPixmap hardwarePreviewPhoto(const ComponentDefinition& component)
{
    if(bentStrip(component))return {};
    initializeHardwareArtwork();
    // Straight front views (owner-provided placeholders, 2026-11-26), named <part>_rgb_fv.
    static const QMap<QString,QString> photos{{"Fans","fan_120_rgb_fv"},{"Strips","led_strip_rgb_fv"},{"Cables","pc_light_cable_fv"},
        {"RAM","ram_rgb_fv"},{"Graphics cards","gpu_rgb_fv"},{"Keyboards","keyboard_rgb_fv"},
        {"Mice","mouse_rgb_fv"},{"Motherboards","mainboard_fv"},{"Cases","pc_case_fv"},
        {"Water blocks","cpu_waterblock_fv"},{"CPU coolers","cpu_cooler_fv"},
        {"RAM accessories","ram_rgb_fv"},{"Fan frames","fan_120_rgb_fv"},{"Light panels","wall_panel_fv"},{"SSD heatsinks","ssd_cooler_fv"},{"Chairs","gaming_chair_fv"},{"Pumps","water_pump_fv"},{"Monitors","monitor_rgb_fv"}};
    const auto category=hardwareArtworkCategory(component);
    auto name=photos.value(category);
    // Owner photos 2026-11-28: the MSI I/O shield part lights only the I/O cover; GPU water blocks have their own.
    if (component.id=="msi.ioshield") name="io_shield_rgb_fv";
    if (category=="Water blocks" && component.name.contains("GPU",Qt::CaseInsensitive)) name="gpu_waterblock_fv";
    if (category=="AiO") {
        // The radiator size in the name picks the photo with that many fans (140 mm fans look alike). Without a size
        // there is no photo: every such cooler used to look like a 240 (owner report 2026-11-30).
        static const QRegularExpression radiator(R"((?<!\d)(120|140|240|280|360|420)(?!\d))");
        if (const auto match=radiator.match(component.name); match.hasMatch()) {
            const int mm=match.captured(1).toInt();
            name=mm<=140 ? "aio_120_rgb_fv" : mm<=280 ? "aio_240_rgb_fv" : "aio_360_rgb_fv";
        }
    }
    if (name.isEmpty()) return {};
    // Devices redraws its thumbnail every preview frame; decode the ~2 MB source once and keep a copy of at
    // most 512x512 px (still 176 px at 200 % DPI). Kept here, not in QPixmapCache: the ~23 photos (up to 1 MB
    // each) overflowed its 10 MB default, so every Attach dialog decoded them again (measured 2026-11-29).
    static QHash<QString,QPixmap> decoded;
    QPixmap photo=decoded.value(name);
    if (photo.isNull()) {
        auto image=QImage(":/hardware/photos/"+name+".png").convertToFormat(QImage::Format_ARGB32);
        // The _fv sources sit on a square transparent canvas; crop to the visible part so wide parts
        // (keyboard, strip) fill their housing instead of shrinking to its height.
        int left=image.width(),top=image.height(),right=-1,bottom=-1;
        for (int y=0;y<image.height();++y) { const auto* line=reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for (int x=0;x<image.width();++x) if (qAlpha(line[x])>8) {
                left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y); } }
        if (right>=left) image=image.copy(QRect(QPoint(left,top),QPoint(right,bottom)));
        photo=QPixmap::fromImage(image);
        // Budget by pixel count, not side length: the cropped strip (1246x91) stays sharp when zoomed.
        const double area=double(photo.width())*photo.height();
        if (area>512.*512.) photo=photo.scaled((photo.size()*std::sqrt(512.*512./area)).expandedTo({1,1}),
                                               Qt::KeepAspectRatio,Qt::SmoothTransformation);
        decoded.insert(name,photo);
    }
    return photo;
}

bool hardwareHousingFixed(const ComponentDefinition& component)
{
    const auto category=hardwareArtworkCategory(component);
    return category!="Strips" && category!="Cables";
}

QRectF hardwareBodyBounds(const ComponentDefinition& component)
{
    if(component.housing.isValid() && hardwareHousingFixed(component))return component.housing;
    QRectF bounds;bool first=true;
    for(int i=0;i<component.positions.size();++i) {
        if(component.nonPhysicalSlots.contains(component.mapping.value(i)))continue;
        const auto point=component.positions[i];
        if(first){bounds=QRectF(point,QSizeF(0,0));first=false;}
        else bounds=QRectF(QPointF(std::min(bounds.left(),point.x()),std::min(bounds.top(),point.y())),
                           QPointF(std::max(bounds.right(),point.x()),std::max(bounds.bottom(),point.y())));
    }
    const auto category=hardwareArtworkCategory(component);
    const double margin=(category=="Strips" || category=="Cables") ? .15 : .5;
    bounds=bounds.adjusted(-margin,-margin,margin,margin);
    if(category=="Cables") {
        // Legacy Strimer metadata stores one addressable row; retain a visible multi-wire cable housing.
        const auto size=bounds.width()>=bounds.height()
            ? QSizeF(bounds.width(),std::max(.7,bounds.height())) : QSizeF(std::max(.7,bounds.width()),bounds.height());
        bounds=QRectF(bounds.center()-QPointF(size.width()/2,size.height()/2),size);
    }
    if(category=="Keyboards") {
        const double width=std::max(.25,bounds.width()-2*margin),height=bounds.height()-2*margin;
        if(component.positions.size()-component.nonPhysicalSlots.size()>20 && height>0) {
            // Register the shared fullsize SVG to the actual per-key coordinate span.
            bounds=bounds.adjusted(margin,margin,-margin,-margin);
            bounds=bounds.adjusted(-width*.5/5.75,-height*.5/1.25,width*.5/5.75,height*.5/1.25);
        } else {
            const auto center=bounds.center();const double scale=width/5.75;
            bounds=QRectF(center-QPointF(6.75*scale/2,2.25*scale/2),QSizeF(6.75*scale,2.25*scale));
        }
    }
    if((category=="Graphics cards" || category=="Light panels") && component.positions.size()-component.nonPhysicalSlots.size()==1) {
        // One address is the logo zone, not the physical size of the whole graphics card. A one-address light
        // panel (Nanoleaf Panel profile) is a whole set driven as one color; 6x6 is an estimate so its photo
        // stays readable (owner 2026-11-29: it was drawn 1x1 grid unit small).
        const double minHeight=category=="Light panels" ? 6.0 : 2.8;
        const auto size=QSizeF(std::max(6.0,bounds.width()),std::max(minHeight,bounds.height()));
        bounds=QRectF(bounds.center()-QPointF(size.width()/2,size.height()/2),size);
    }
    if(category=="Fans") {
        const double side=std::max(bounds.width(),bounds.height());
        bounds=QRectF(bounds.center()-QPointF(side/2,side/2),QSizeF(side,side));
    }
    return bounds;
}

double hardwarePreviewLedRadius(const ComponentDefinition& component,QSizeF scale)
{
    QVector<std::pair<double,double>> points;
    for(int i=0;i<component.positions.size();++i)if(!component.nonPhysicalSlots.contains(component.mapping.value(i)))
        points.append({component.positions[i].x()*20*scale.width(),component.positions[i].y()*20*scale.height()});
    std::sort(points.begin(),points.end());points.erase(std::unique(points.begin(),points.end()),points.end());
    // A closest-pair sweep bounds dense imports without quadratic work on large custom definitions.
    double distance=18.;qsizetype left=0;
    std::set<std::pair<double,double>> active;
    for(const auto& point:points) {
        while(left<points.size() && points[left].first<point.first-distance) {
            active.erase({points[left].second,points[left].first});++left;
        }
        auto it=active.lower_bound({point.second-distance,-std::numeric_limits<double>::infinity()});
        for(;it!=active.end() && it->first<=point.second+distance;++it)
            distance=std::min(distance,std::hypot(point.first-it->second,point.second-it->first));
        active.insert({point.second,point.first});
    }
    const auto body=hardwareBodyBounds(component);
    return std::min({6.,distance*.36,body.width()*20*scale.width()*.15,body.height()*20*scale.height()*.15});
}

namespace {
QPixmap muted(const QPixmap& photo);
void drawStripTiles(QPainter& painter,const QVector<QPointF>& leds,bool mute=false);
// In wire order: the strip runs along the LED chain, not along the stored rows (owner report 2026-12-20: after
// rewiring, the drawn strip cut across the shape).
QVector<QPointF> physicalLeds(const ComponentDefinition& component)
{
    QVector<int> rows;
    for(int i=0;i<component.positions.size();++i)
        if(!component.nonPhysicalSlots.contains(component.mapping.value(i)))rows.append(i);
    std::stable_sort(rows.begin(),rows.end(),[&](int a,int b){return component.mapping.value(a)<component.mapping.value(b);});
    QVector<QPointF> leds;
    for(const int row:rows)leds.append(component.positions[row]);
    return leds;
}
}

void drawHardwareArtwork(QPainter& painter,const QString& category,const QRectF& bounds,bool mute)
{
    if(!bounds.isValid() || !std::isfinite(bounds.width()) || !std::isfinite(bounds.height()))return;
    initializeHardwareArtwork();
    static const QMap<QString,QString> files{{"Strips","strip"},{"RAM","ram"},
        {"Graphics cards","gpu"},{"Keyboards","keyboard"},{"Mice","mouse"},{"Pumps","pump"},
        {"AiO","aio"},{"Motherboards","motherboard"},{"Cables","cable"},{"Strip LED","strip-led"}};
    const auto file=files.value(category,"other");
    static QMap<QString,QSharedPointer<QSvgRenderer>> renderers;
    auto& renderer=renderers[file];
    if(!renderer)renderer=QSharedPointer<QSvgRenderer>::create(":/hardware/"+file+".svg");
    const auto render=[&](const QRectF& target) {
        const auto transform=painter.deviceTransform();
        const int width=int(std::clamp(std::ceil(QLineF(transform.map(target.topLeft()),transform.map(target.topRight())).length()),1.,2048.));
        const int height=int(std::clamp(std::ceil(QLineF(transform.map(target.topLeft()),transform.map(target.bottomLeft())).length()),1.,2048.));
        const auto key=QString(mute ? "hardware-muted:%1:%2:%3" : "hardware:%1:%2:%3").arg(file).arg(width).arg(height);
        QPixmap image;
        // Static SVG housings do not change with playback; retain bounded, resolution-specific raster artwork.
        if(!QPixmapCache::find(key,&image)) {
            image=QPixmap(width,height);image.fill(Qt::transparent);
            QPainter raster(&image);raster.setRenderHint(QPainter::Antialiasing);
            renderer->render(&raster,QRectF(0,0,width,height));raster.end();if(mute)image=muted(image);QPixmapCache::insert(key,image);
        }
        painter.drawPixmap(target,image,QRectF(0,0,width,height));
    };
    painter.save();
    if((category=="RAM" || category=="Strips" || category=="Cables") && bounds.height()>bounds.width()) {
        painter.translate(bounds.center());painter.rotate(90);
        render(QRectF(-bounds.height()/2,-bounds.width()/2,bounds.height(),bounds.width()));
    } else render(bounds);
    painter.restore();
}

void drawHardwareComponentArtwork(QPainter& painter,const ComponentDefinition& component,bool mute)
{
    const auto category=hardwareArtworkCategory(component);const auto bounds=hardwareBodyBounds(component);
    painter.save();
    if(bentStrip(component)) {
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        drawStripTiles(painter,physicalLeds(component),mute);
    } else if(category=="Strips") {
        // SVG housing plus one SVG package per real LED; dense preview markers must not hide this artwork.
        drawHardwareArtwork(painter,category,bounds,mute);
        const double half=component.positions.size()>1
            ? std::min(.10,.35*std::max(bounds.width()-.3,bounds.height()-.3)/(component.positions.size()-1)) : .10;
        for(int i=0;i<component.positions.size();++i)if(!component.nonPhysicalSlots.contains(component.mapping.value(i))) {
            const auto point=component.positions[i];
            drawHardwareArtwork(painter,"Strip LED",QRectF(point-QPointF(half,half),QSizeF(2*half,2*half)),mute);
        }
    } else if(category=="Mice" && bounds.width()>bounds.height()) {
        // Legacy imports can bake the mouse's quarter-turn into its LED coordinates before placement rotation.
        painter.translate(bounds.center());painter.rotate(90);
        drawHardwareArtwork(painter,category,QRectF(-bounds.height()/2,-bounds.width()/2,bounds.height(),bounds.width()),mute);
    } else drawHardwareArtwork(painter,category,bounds,mute);
    painter.restore();
}

namespace {
// Editor artwork is slightly desaturated so LED markers and colors stay the focus.
QPixmap desaturated(const QPixmap& photo)
{
    static QHash<qint64,QPixmap> cache;
    if(auto it=cache.constFind(photo.cacheKey()); it!=cache.cend()) return *it;
    auto image=photo.toImage().convertToFormat(QImage::Format_ARGB32);
    for(int y=0;y<image.height();++y) { auto* line=reinterpret_cast<QRgb*>(image.scanLine(y));
        for(int x=0;x<image.width();++x) { const auto c=line[x]; const int g=qGray(c);
            line[x]=qRgba((qRed(c)+g)/2,(qGreen(c)+g)/2,(qBlue(c)+g)/2,qAlpha(c)); } }
    const auto result=QPixmap::fromImage(image);
    if(cache.size()>16) cache.clear(); // a handful of editor photos; never grows with use
    cache.insert(photo.cacheKey(),result);
    return result;
}
// Layout canvas: 40 % brightness (60 % until R58, owner 2026-11-30) and only a fifth of the color, still opaque over the effect raster.
QPixmap muted(const QPixmap& photo)
{
    static QHash<qint64,QPixmap> cache;
    if(auto it=cache.constFind(photo.cacheKey()); it!=cache.cend()) return *it;
    auto image=photo.toImage().convertToFormat(QImage::Format_ARGB32);
    for(int y=0;y<image.height();++y) { auto* line=reinterpret_cast<QRgb*>(image.scanLine(y));
        for(int x=0;x<image.width();++x) { const auto c=line[x]; const int g=qGray(c);
            const auto mix=[g](int channel){return int(.4*(g+.2*(channel-g)));};
            line[x]=qRgba(mix(qRed(c)),mix(qGreen(c)),mix(qBlue(c)),qAlpha(c)); } }
    const auto result=QPixmap::fromImage(image);
    if(cache.size()>64) cache.clear(); // one per photo in use; never grows with use
    cache.insert(photo.cacheKey(),result);
    return result;
}
// The strip tiles are drawn edge to edge, so they are loaded as they are (no alpha crop).
QPixmap stripPart(const QString& name,bool mute)
{
    initializeHardwareArtwork();
    QPixmap pixmap;
    const auto key="hardware-strip:"+name;
    if(!QPixmapCache::find(key,&pixmap)) { pixmap=QPixmap(":/hardware/photos/"+name+".png"); QPixmapCache::insert(key,pixmap); }
    return mute ? muted(pixmap) : desaturated(pixmap);
}
// Owner idea 2026-11-27 (plan Task 8): connector + one fixed square tile per LED; a gap wider than a tile
// is filled with plain band. Tiles never scale with the LED distance. The images' outer 2 px are a soft
// edge, so only [2, 254) is drawn and neighbouring tiles meet without a seam.
void drawStripTiles(QPainter& painter,const QVector<QPointF>& leds,bool mute)
{
    const auto tile=stripPart("led_strip_tile_fv",mute), band=stripPart("led_strip_band_fv",mute), plug=stripPart("led_strip_connector_fv",mute);
    const double t=kStripTile, inner=252;
    const QRectF source(2,2,inner,inner);
    for(int i=0;i<leds.size();++i) {
        const bool last=i+1==leds.size();
        const auto direction=last ? leds[i]-leds[i-1] : leds[i+1]-leds[i];
        const double length=std::hypot(direction.x(),direction.y());
        painter.save(); painter.translate(leds[i]);
        if(length>1e-9) painter.rotate(qRadiansToDegrees(std::atan2(direction.y(),direction.x())));
        painter.drawPixmap(QRectF(-t/2,-t/2,t,t),tile,source);
        if(i==0) { const double width=t*(plug.width()-2)/inner; painter.drawPixmap(QRectF(-t/2-width,-t/2,width,t),plug,QRectF(0,2,plug.width()-2,inner)); }
        if(!last) for(double at=t/2;at<length-t/2-1e-9;at+=t) {
            const double piece=std::min(t,length-t/2-at);
            painter.drawPixmap(QRectF(at,-t/2,piece,t),band,QRectF(2,2,inner*piece/t,inner));
        }
        painter.restore();
    }
}
}

namespace { bool drawHousingPhoto(QPainter& painter,const ComponentDefinition& component,bool dim); }

void drawHardwareEditorArtwork(QPainter& painter,const ComponentDefinition& component)
{
    // Owner decision 2026-11-26/27: dimmed straight-view photo for every fixed housing, keyboards included
    // (its keys need not line up exactly with the LED positions). Strips are built from fixed tiles,
    // cables stretch only their sleeve between the connectors (below).
    const auto category=hardwareArtworkCategory(component);
    const auto leds=physicalLeds(component);
    const bool strip=category=="Strips" && leds.size()>=2;
    if(strip) {
        painter.save(); painter.setOpacity(.4); painter.setRenderHint(QPainter::SmoothPixmapTransform);
        drawStripTiles(painter,leds); painter.restore(); return;
    }
    if(!drawHousingPhoto(painter,component,true)) drawHardwareComponentArtwork(painter,component);
}

void drawHardwareLayoutArtwork(QPainter& painter,const ComponentDefinition& component)
{
    // Owner decision 2026-11-30: muted, so the photo's own rainbow does not outshine the sampled LEDs.
    if(hardwareArtworkCategory(component)=="Strips" || !drawHousingPhoto(painter,component,false))
        drawHardwareComponentArtwork(painter,component,true); // Drawings as well, e.g. the LED strip.
}

namespace {
// The owner photo in the component's housing; returns false when the part has none. The Component Editor
// dims it (desaturated, 40 %) so its LED markers stay the focus; the Layout canvas shows it desaturated at 40 % brightness.
bool drawHousingPhoto(QPainter& painter,const ComponentDefinition& component,bool dim)
{
    const auto category=hardwareArtworkCategory(component);
    const auto photo=hardwareHousingFixed(component) || category=="Cables" ? hardwarePreviewPhoto(component) : QPixmap();
    if(photo.isNull()) return false;
    const auto dimmed=dim ? desaturated(photo) : muted(photo);
    painter.save(); if(dim) painter.setOpacity(.4); painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if(category=="Cables") {
        // Owner photo 2026-11-27: connectors keep their proportions, only the uniform sleeve between them
        // stretches to the cable length. Fractions measured on the cropped pc_light_cable_fv (1219 px wide).
        auto body=hardwareBodyBounds(component);
        if(body.height()>body.width()) {
            painter.translate(body.center()); painter.rotate(90);
            body=QRectF(-body.height()/2,-body.width()/2,body.height(),body.width());
        }
        const double w=dimmed.width(),h=dimmed.height(),head=.195*w,tail=.87*w,scale=body.height()/h;
        const double headWidth=head*scale,tailWidth=(w-tail)*scale,sleeve=std::max(0.,body.width()-headWidth-tailWidth);
        painter.drawPixmap(QRectF(body.left(),body.top(),headWidth,body.height()),dimmed,QRectF(0,0,head,h));
        painter.drawPixmap(QRectF(body.left()+headWidth,body.top(),sleeve,body.height()),dimmed,QRectF(head,0,tail-head,h));
        painter.drawPixmap(QRectF(body.left()+headWidth+sleeve,body.top(),tailWidth,body.height()),dimmed,QRectF(tail,0,w-tail,h));
    } else {
        const auto housing=hardwareBodyBounds(component);
        // Never stretched. The Layout canvas grows a part without its own housing frame to the photo's aspect,
        // as Devices does (a case lights only a narrow front strip; owner 2026-11-29); the editor fits it.
        auto size=QSizeF(photo.size());
        size.scale(housing.size(),!dim && !component.housing.isValid() ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);
        painter.drawPixmap(QRectF(housing.center()-QPointF(size.width()/2,size.height()/2),size),dimmed,dimmed.rect());
    }
    painter.restore();
    return true;
}
}
