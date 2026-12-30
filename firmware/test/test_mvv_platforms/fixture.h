#pragma once

// get_departures of www.mvv-muenchen.de on 2026-12-30, shortened to two Departures of each Platform
// and to the fields that list Platforms.
// Moosach Bahnhof (de:09162:300): U-Bahn and bus stops.
static const char* const kMoosach =
    R"json({"error":"","departures":[{"track":"5","departureDate":"20261230","departurePlanned":"08:0)json"
    R"json(4"},{"track":"5","departureDate":"20261230","departurePlanned":"08:04"},{"track":"Pos. 3",)json"
    R"json("departureDate":"20261230","departurePlanned":"08:05"},{"track":"U-Bahn Gleis 2","departur)json"
    R"json(eDate":"20261230","departurePlanned":"08:05"},{"track":"Pos. 1","departureDate":"20261230")json"
    R"json(,"departurePlanned":"08:07"},{"track":"Pos. 7","departureDate":"20261230","departurePlanne)json"
    R"json(d":"08:09"},{"track":"U-Bahn Gleis 2","departureDate":"20261230","departurePlanned":"08:10)json"
    R"json("},{"track":"Pos. 5","departureDate":"20261230","departurePlanned":"08:11"},{"track":"Pos.)json"
    R"json( 4","departureDate":"20261230","departurePlanned":"08:11"},{"track":"Pos. 6","departureDat)json"
    R"json(e":"20261230","departurePlanned":"08:12"},{"track":"Pos. 3","departureDate":"20261230","de)json"
    R"json(parturePlanned":"08:15"},{"track":"4","departureDate":"20261230","departurePlanned":"08:16)json"
    R"json("},{"track":"4","departureDate":"20261230","departurePlanned":"08:16"},{"track":"Pos. 1",")json"
    R"json(departureDate":"20261230","departurePlanned":"08:17"},{"track":"Pos. 8","departureDate":"2)json"
    R"json(0261230","departurePlanned":"08:20"},{"track":"Pos. 5","departureDate":"20261230","departu)json"
    R"json(rePlanned":"08:21"},{"track":"Pos. 6","departureDate":"20261230","departurePlanned":"08:21)json"
    R"json("},{"track":"Pos. 7","departureDate":"20261230","departurePlanned":"08:29"},{"track":"Pos.)json"
    R"json( 4","departureDate":"20261230","departurePlanned":"08:31"},{"track":"Pos. 8","departureDat)json"
    R"json(e":"20261230","departurePlanned":"08:32"}]})json";
// Marienplatz (de:09162:2), with one Departure that names no Platform.
static const char* const kMarienplatz =
    R"json({"error":"","departures":[{"track":"2","departureDate":"20261230","departurePlanned":"07:5)json"
    R"json(8"},{"track":"2","departureDate":"20261230","departurePlanned":"07:58"},{"track":"1","depa)json"
    R"json(rtureDate":"20261230","departurePlanned":"08:03"},{"track":"1","departureDate":"20261230",)json"
    R"json("departurePlanned":"08:05"},{"track":"U-Bahn Gleis 2","departureDate":"20261230","departur)json"
    R"json(ePlanned":"08:06"},{"track":"U-Bahn Gleis 1","departureDate":"20261230","departurePlanned")json"
    R"json(:"08:06"},{"track":"U-Bahn Gleis 1","departureDate":"20261230","departurePlanned":"08:08"})json"
    R"json(,{"track":"U-Bahn Gleis 2","departureDate":"20261230","departurePlanned":"08:09"},{"track")json"
    R"json(:"","departureDate":"20261230","departurePlanned":"08:13"}]})json";
