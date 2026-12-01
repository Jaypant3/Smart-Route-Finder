#pragma once

#include <string>
#include <unordered_map>
#include <vector>

struct City {
    std::string name;
    double latitude = 0.0;
    double longitude = 0.0;
};

enum class Traffic { Low, Moderate, Heavy };

struct Road {
    int from = -1;
    int to = -1;
    double distanceKm = 0.0;
    double baseMinutes = 0.0;
    double toll = 0.0;
    double reliability = 100.0;
    double fuelFactor = 1.0;
    Traffic traffic = Traffic::Moderate;
    bool blocked = false;
};

struct Neighbor {
    int city = -1;
    int road = -1;
};

class Graph {
public:
    bool loadOrCreate(const std::string& directory);
    bool save(const std::string& directory) const;
    void loadSampleData();

    int addCity(const City& city);
    bool addRoad(const Road& road);
    bool updateRoad(int roadId, const Road& road);
    bool removeRoad(int roadId);
    bool setBlocked(int roadId, bool blocked);
    bool setTraffic(int roadId, Traffic traffic);

    int cityId(const std::string& name) const;
    const std::vector<City>& cities() const;
    const std::vector<Road>& roads() const;
    const City& city(int id) const;
    const Road& road(int id) const;
    std::vector<Neighbor> neighbors(int cityId) const;
    int roadIdBetween(int cityA, int cityB) const;

    static std::string trafficName(Traffic traffic);
    static bool parseTraffic(const std::string& value, Traffic& traffic);

private:
    void rebuildAdjacency();
    void rebuildCityIndex();

    std::vector<City> cities_;
    std::vector<Road> roads_;
    std::vector<std::vector<Neighbor>> adjacency_;
    std::unordered_map<std::string, int> cityIndex_;
};
