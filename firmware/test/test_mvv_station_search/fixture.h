#pragma once

// Recorded from the MVV stop finder on 2026-12-30 and trimmed. "Furstenried": two Stations and a
// point of interest.
static const char kFurstenried[] =
    R"json({"locations":[{"id":"de:09162:1500","isGlobalId":true,"name":"München, Fürstenried West","disassembledName":"Fürstenried West","type":"stop"},{"id":"de:09162:1602","isGlobalId":true,"name":"München, Fürstenrieder Straße","disassembledName":"Fürstenrieder Straße","type":"stop"},{"id":"poiID:40081884:9162000:-1:Fürstenried West:München:Fürstenried West:ANY:POI:1278013:5878410:MRCV:BAY","name":"München, Fürstenried West","disassembledName":"Fürstenried West","type":"poi"}]})json";

// "Mar": a suburb, two Stations in Munich and one in another town.
static const char kMar[] =
    R"json({"locations":[{"id":"suburbID:9184138:3:Martinsried:1274985:5874953:MRCV","name":"Martinsried","type":"suburb"},{"id":"de:09162:2","isGlobalId":true,"name":"München, Marienplatz","disassembledName":"Marienplatz","type":"stop"},{"id":"de:09175:3970","isGlobalId":true,"name":"Markt Schwaben, Markt Schwaben","disassembledName":"Markt Schwaben","type":"stop"},{"id":"de:09162:370","isGlobalId":true,"name":"München, Moosacher St.-Martins-Platz","disassembledName":"Moosacher St.-Martins-Platz","type":"stop"}]})json";

static const char kNoHit[] = R"json({"locations":[]})json";
