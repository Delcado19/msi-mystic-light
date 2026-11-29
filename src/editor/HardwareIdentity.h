#pragma once
#include "components/ComponentCatalog.h"
#include <QRegularExpression>

// Presentation only: never rewrite a saved product's wire mapping or custom geometry.
inline QString hardwareManufacturer(const ComponentDefinition& c)
{
    if(c.manufacturer.compare("LianLi",Qt::CaseInsensitive)==0)return "Lian Li";
    if(!c.manufacturer.isEmpty()) return c.manufacturer;
    const auto text=c.name+" "+c.id;
    for(const auto* brand:{"Phanteks","Roccat","Razer","SteelSeries","Gigabyte","ADATA","MSI","Corsair","Lian Li","NZXT","ASUS","Cooler Master","Thermaltake","be quiet!"})
        if(text.contains(QLatin1String(brand),Qt::CaseInsensitive)) return QLatin1String(brand);
    if(text.contains("M25",Qt::CaseInsensitive) || text.contains("Glacier",Qt::CaseInsensitive) || text.contains("D30",Qt::CaseInsensitive)) return "Phanteks";
    return "Generic";
}
inline QString hardwareName(const ComponentDefinition& c,int chainPosition=0)
{
    // Compiled once: the Attach dialog sorts ~700 products by name, and compiling six expressions per call
    // made that take ~0.3 s (deferred item 2026-11-28, measured 2026-11-29).
    static const auto insensitive=QRegularExpression::CaseInsensitiveOption;
    static const QRegularExpression lianLi("\\bLianLi\\b",insensitive),pump("/\\s*pump\\b",insensitive),
        phantek("\\bPhantek\\b",insensitive),chainSuffix("\\s*#\\d+\\b"),housingColor("\\b(?:black|white)\\b",insensitive),
        aimo("\\bAimo\\b",insensitive);
    auto name=c.name.trimmed(); const auto brand=hardwareManufacturer(c);
    name.replace(lianLi,"Lian Li");
    if(name.contains("Glacier",Qt::CaseInsensitive)) name.replace(pump,"/ AiO");
    name.replace(phantek,"Phanteks");
    if(!name.startsWith(brand,Qt::CaseInsensitive)) name=brand+" "+name;
    name.remove(chainSuffix);
    // Housing color does not identify a lighting model; retain all electrical/model suffixes.
    name.remove(housingColor);
    name.replace(aimo,"AIMO");
    name=name.simplified();
    while(name.startsWith(brand+" "+brand+" ",Qt::CaseInsensitive))name=name.mid(brand.size()+1);
    if(chainPosition>0) name+=" #"+QString::number(chainPosition);
    return name;
}
inline QString hardwareCategory(const ComponentDefinition& c)
{
    const auto text=(c.id+" "+c.name).toLower();
    // These two rules override a stored category on purpose: older copies carry stale ones (pump, GPU).
    // Imported Glacier metadata labels the lit pump zone; the product itself is an AiO.
    if(text.contains("glacier")) return "AiO";
    // Strimer power extensions: rows of LEDs side by side, their own category (owner decision 2026-11-29;
    // were Strips, then Cables). They are still drawn as a lit cable (hardwareArtworkCategory).
    if(text.contains("strimer") || text.contains("strimmer")) return "Strimers";
    if(!c.category.isEmpty()) return c.category;
    if(text.contains("pump")) return "Pumps";
    if(text.contains("aio") || text.contains("glacier")) return "AiO";
    if(text.contains("fan") || text.contains("m25") || text.contains("d30")) return "Fans";
    if(text.contains("vulcan") || text.contains("apex") || text.contains("keyboard")) return "Keyboards";
    if(text.contains("basilisk") || text.contains("kone") || text.contains("mouse")) return "Mice";
    if(text.contains("ram") || text.contains("lancer")) return "RAM";
    if(text.contains("gpu") || text.contains("rtx")) return "Graphics cards";
    if(text.contains("ioshield") || text.contains("motherboard")) return "Motherboards";
    if(text.contains("strip") || text.contains("neon") || text.contains("nv5")) return "Strips";
    return "Other";
}
