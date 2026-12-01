#include "Graph.h"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <exception>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

namespace {
bool ensureDirectory(const std::string& directory) {
#ifdef _WIN32
    if (_mkdir(directory.c_str()) == 0 || errno == EEXIST) return true;
#else
    if (mkdir(directory.c_str(), 0755) == 0 || errno == EEXIST) return true;
#endif
    return false;
}

std::string joinedPath(const std::string& directory, const std::string& file) {
    if (directory.empty()) return file;
    const char last = directory.back();
    return directory + ((last == '/' || last == '\\') ? "" : "/") + file;
}

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::string normalizedName(std::string value) {
    value = trim(value);
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

bool parseInt(const std::string& text, int& value) {
    try {
        std::size_t used = 0;
        value = std::stoi(text, &used);
        return used == text.size();
    } catch (const std::exception&) {
        return false;
    }
}

bool parseDouble(const std::string& text, double& value) {
    try {
        std::size_t used = 0;
        value = std::stod(text, &used);
        return used == text.size() && std::isfinite(value);
    } catch (const std::exception&) {
        return false;
    }
}
}

bool Graph::loadOrCreate(const std::string& directory) {
    if (!ensureDirectory(directory)) return false;
    const std::string cityFile = joinedPath(directory, "cities.csv");
    const std::string roadFile = joinedPath(directory, "roads.csv");
    std::ifstream cityProbe(cityFile), roadProbe(roadFile);
    if (!cityProbe && !roadProbe) {
        loadSampleData();
        return save(directory);
    }
    if (!cityProbe || !roadProbe) return false;
    cityProbe.close();
    roadProbe.close();

    std::ifstream citiesInput(cityFile);
    std::ifstream roadsInput(roadFile);
    if (!citiesInput || !roadsInput) return false;

    std::string header;
    if (!std::getline(citiesInput, header) || header != "name,latitude,longitude" ||
        !std::getline(roadsInput, header) ||
        header != "from,to,distance_km,base_minutes,toll,reliability,fuel_factor,traffic,blocked")
        return false;
    Graph loadedGraph;
    std::string line;
    while (std::getline(citiesInput, line)) {
        std::stringstream row(line);
        std::string name, latitude, longitude;
        if (!std::getline(row, name, ',') || !std::getline(row, latitude, ',') ||
            !std::getline(row, longitude, ',')) return false;
        City cityEntry;
        cityEntry.name = trim(name);
        if (!parseDouble(latitude, cityEntry.latitude) ||
            !parseDouble(longitude, cityEntry.longitude) || loadedGraph.addCity(cityEntry) < 0)
            return false;
    }

    while (std::getline(roadsInput, line)) {
        std::stringstream row(line);
        std::string from, to, distance, minutes, toll, reliability, fuelFactor, traffic, blocked;
        if (!std::getline(row, from, ',') || !std::getline(row, to, ',') ||
            !std::getline(row, distance, ',') || !std::getline(row, minutes, ',') ||
            !std::getline(row, toll, ',') || !std::getline(row, reliability, ',') ||
            !std::getline(row, fuelFactor, ',') || !std::getline(row, traffic, ',') ||
            !std::getline(row, blocked, ',')) return false;
        Road roadEntry;
        int fromId, toId, blockedValue;
        if (!parseInt(from, fromId) || !parseInt(to, toId) ||
            !parseDouble(distance, roadEntry.distanceKm) ||
            !parseDouble(minutes, roadEntry.baseMinutes) ||
            !parseDouble(toll, roadEntry.toll) ||
            !parseDouble(reliability, roadEntry.reliability) ||
            !parseDouble(fuelFactor, roadEntry.fuelFactor) ||
            !parseInt(blocked, blockedValue) ||
            !parseTraffic(trim(traffic), roadEntry.traffic) ||
            (blockedValue != 0 && blockedValue != 1)) return false;
        roadEntry.from = fromId;
        roadEntry.to = toId;
        roadEntry.blocked = blockedValue != 0;
        if (!loadedGraph.addRoad(roadEntry)) return false;
    }
    if (loadedGraph.cities_.empty()) return false;
    cities_ = std::move(loadedGraph.cities_);
    roads_ = std::move(loadedGraph.roads_);
    rebuildAdjacency();
    rebuildCityIndex();
    return true;
}

bool Graph::save(const std::string& directory) const {
    if (!ensureDirectory(directory)) return false;
    std::ofstream cityFile(joinedPath(directory, "cities.csv"), std::ios::trunc);
    std::ofstream roadFile(joinedPath(directory, "roads.csv"), std::ios::trunc);
    if (!cityFile || !roadFile) return false;
    cityFile << "name,latitude,longitude\n";
    for (const City& entry : cities_)
        cityFile << entry.name << ',' << entry.latitude << ',' << entry.longitude << '\n';
    roadFile << "from,to,distance_km,base_minutes,toll,reliability,fuel_factor,traffic,blocked\n";
    for (const Road& entry : roads_)
        roadFile << entry.from << ',' << entry.to << ',' << entry.distanceKm << ','
                 << entry.baseMinutes << ',' << entry.toll << ',' << entry.reliability << ','
                 << entry.fuelFactor << ',' << trafficName(entry.traffic) << ','
                 << (entry.blocked ? 1 : 0) << '\n';
    return cityFile.good() && roadFile.good();
}

void Graph::loadSampleData() {
    cities_.clear();
    roads_.clear();
    adjacency_.clear();
    cityIndex_.clear();
    const std::vector<City> entries = {
        {"Jaipur",26.9124,75.7873},{"Ajmer",26.4499,74.6399},{"Jodhpur",26.2389,73.0243},
        {"Udaipur",24.5854,73.7125},{"Kota",25.2138,75.8648},{"Bikaner",28.0229,73.3119},
        {"Jaisalmer",26.9157,70.9083},{"Alwar",27.5530,76.6346},{"Bharatpur",27.2152,77.5030},
        {"Sikar",27.6094,75.1399},{"Chittorgarh",24.8887,74.6269},{"Bhilwara",25.3407,74.6269},
        {"Mount Abu",24.5926,72.7156},{"Pushkar",26.4897,74.5511},{"Sri Ganganagar",29.9038,73.8772},
        {"Delhi",28.6139,77.2090},{"Mumbai",19.0760,72.8777},{"Ahmedabad",23.0225,72.5714},
        {"Chandigarh",30.7333,76.7794},{"Agra",27.1767,78.0081},{"Lucknow",26.8467,80.9462},
        {"Indore",22.7196,75.8577},{"Bhopal",23.2599,77.4126},{"Vadodara",22.3072,73.1812},
        {"Surat",21.1702,72.8311},{"Gurgaon",28.4595,77.0266},{"Noida",28.5355,77.3910},
        {"Dehradun",30.3165,78.0322},{"Amritsar",31.6340,74.8723},{"Pune",18.5204,73.8567}
    };
    for (const City& entry : entries) addCity(entry);
    auto add = [this](const char* a, const char* b, double km, double minutes,
                      double toll, double reliability, double fuel, Traffic traffic) {
        addRoad({cityId(a), cityId(b), km, minutes, toll, reliability, fuel, traffic, false});
    };
    const Traffic low = Traffic::Low, moderate = Traffic::Moderate, heavy = Traffic::Heavy;
    add("Jaipur","Ajmer",135,135,90,94,1.00,moderate);
    add("Jaipur","Alwar",150,165,110,91,1.05,moderate);
    add("Jaipur","Bharatpur",185,180,120,92,1.02,moderate);
    add("Jaipur","Sikar",115,120,45,93,0.98,low);
    add("Jaipur","Kota",250,240,180,92,1.08,moderate);
    add("Jaipur","Bikaner",335,330,170,89,1.12,low);
    add("Jaipur","Delhi",280,270,240,90,1.12,heavy);
    add("Jaipur","Agra",240,240,190,88,1.15,moderate);
    add("Jaipur","Udaipur",395,390,260,90,1.10,moderate);
    add("Ajmer","Pushkar",15,25,0,96,0.95,low);
    add("Ajmer","Jodhpur",200,210,130,91,1.04,moderate);
    add("Ajmer","Bhilwara",190,195,120,90,1.06,moderate);
    add("Jodhpur","Jaisalmer",285,270,80,87,1.14,low);
    add("Jodhpur","Bikaner",250,255,90,89,1.08,low);
    add("Jodhpur","Udaipur",250,255,150,90,1.08,moderate);
    add("Udaipur","Mount Abu",165,180,95,88,1.20,moderate);
    add("Udaipur","Chittorgarh",115,120,65,91,1.02,low);
    add("Udaipur","Ahmedabad",260,255,210,92,1.06,moderate);
    add("Chittorgarh","Bhilwara",55,60,25,94,0.98,low);
    add("Chittorgarh","Kota",175,180,100,91,1.05,moderate);
    add("Kota","Indore",290,300,175,88,1.13,moderate);
    add("Bikaner","Sri Ganganagar",250,255,100,88,1.09,low);
    add("Alwar","Delhi",165,165,140,90,1.08,heavy);
    add("Bharatpur","Agra",60,65,45,90,1.04,moderate);
    add("Sikar","Bikaner",220,225,95,89,1.08,low);
    add("Delhi","Gurgaon",35,55,35,90,1.15,heavy);
    add("Delhi","Noida",25,45,25,89,1.16,heavy);
    add("Delhi","Chandigarh",245,240,210,92,1.05,heavy);
    add("Delhi","Dehradun",250,270,180,90,1.08,moderate);
    add("Delhi","Amritsar",450,420,340,91,1.06,moderate);
    add("Agra","Lucknow",335,210,320,93,1.02,moderate);
    add("Agra","Bhopal",540,510,290,87,1.13,moderate);
    add("Lucknow","Dehradun",550,510,250,86,1.12,moderate);
    add("Indore","Bhopal",195,195,115,91,1.04,moderate);
    add("Indore","Mumbai",585,570,430,89,1.10,heavy);
    add("Indore","Ahmedabad",385,390,250,90,1.08,moderate);
    add("Bhopal","Mumbai",775,750,520,88,1.14,moderate);
    add("Ahmedabad","Vadodara",110,105,95,94,0.98,heavy);
    add("Ahmedabad","Mumbai",530,510,420,91,1.07,heavy);
    add("Vadodara","Surat",150,145,100,93,1.00,heavy);
    add("Surat","Mumbai",285,270,240,91,1.05,heavy);
    add("Mumbai","Pune",150,180,160,91,1.10,heavy);
    add("Pune","Indore",590,570,350,88,1.11,moderate);
}

int Graph::addCity(const City& entry) {
    City normalized = entry;
    normalized.name = trim(normalized.name);
    if (normalized.name.empty() || normalized.name.find(',') != std::string::npos ||
        !std::isfinite(normalized.latitude) || !std::isfinite(normalized.longitude) ||
        normalized.latitude < -90 || normalized.latitude > 90 ||
        normalized.longitude < -180 || normalized.longitude > 180 ||
        cityId(normalized.name) >= 0) return -1;
    cities_.push_back(normalized);
    adjacency_.emplace_back();
    const int id = static_cast<int>(cities_.size() - 1);
    cityIndex_[normalizedName(normalized.name)] = id;
    return id;
}

bool Graph::addRoad(const Road& entry) {
    if (entry.from < 0 || entry.to < 0 || entry.from == entry.to ||
        static_cast<std::size_t>(entry.from) >= cities_.size() ||
        static_cast<std::size_t>(entry.to) >= cities_.size() ||
        !std::isfinite(entry.distanceKm) || !std::isfinite(entry.baseMinutes) ||
        !std::isfinite(entry.toll) || !std::isfinite(entry.reliability) ||
        !std::isfinite(entry.fuelFactor) ||
        entry.distanceKm <= 0 || entry.baseMinutes <= 0 || entry.toll < 0 ||
        entry.reliability < 0 || entry.reliability > 100 || entry.fuelFactor <= 0 ||
        (entry.traffic != Traffic::Low && entry.traffic != Traffic::Moderate &&
         entry.traffic != Traffic::Heavy) ||
        roadIdBetween(entry.from, entry.to) >= 0) return false;
    roads_.push_back(entry);
    const int roadId = static_cast<int>(roads_.size() - 1);
    adjacency_[static_cast<std::size_t>(entry.from)].push_back({entry.to, roadId});
    adjacency_[static_cast<std::size_t>(entry.to)].push_back({entry.from, roadId});
    return true;
}

bool Graph::updateRoad(int roadId, const Road& entry) {
    if (roadId < 0 || static_cast<std::size_t>(roadId) >= roads_.size() ||
        entry.from < 0 || entry.to < 0 || entry.from == entry.to ||
        static_cast<std::size_t>(entry.from) >= cities_.size() ||
        static_cast<std::size_t>(entry.to) >= cities_.size() ||
        !std::isfinite(entry.distanceKm) || !std::isfinite(entry.baseMinutes) ||
        !std::isfinite(entry.toll) || !std::isfinite(entry.reliability) ||
        !std::isfinite(entry.fuelFactor) ||
        entry.distanceKm <= 0 || entry.baseMinutes <= 0 || entry.toll < 0 ||
        entry.reliability < 0 || entry.reliability > 100 || entry.fuelFactor <= 0)
        return false;
    if (entry.traffic != Traffic::Low && entry.traffic != Traffic::Moderate &&
        entry.traffic != Traffic::Heavy) return false;
    const int duplicate = roadIdBetween(entry.from, entry.to);
    if (duplicate >= 0 && duplicate != roadId) return false;
    roads_[static_cast<std::size_t>(roadId)] = entry;
    rebuildAdjacency();
    return true;
}

bool Graph::removeRoad(int id) {
    if (id < 0 || static_cast<std::size_t>(id) >= roads_.size()) return false;
    roads_.erase(roads_.begin() + id);
    rebuildAdjacency();
    return true;
}
bool Graph::setBlocked(int id, bool value) {
    if (id < 0 || static_cast<std::size_t>(id) >= roads_.size()) return false;
    roads_[static_cast<std::size_t>(id)].blocked = value;
    return true;
}
bool Graph::setTraffic(int id, Traffic value) {
    if (id < 0 || static_cast<std::size_t>(id) >= roads_.size() ||
        (value != Traffic::Low && value != Traffic::Moderate && value != Traffic::Heavy))
        return false;
    roads_[static_cast<std::size_t>(id)].traffic = value;
    return true;
}
int Graph::cityId(const std::string& name) const {
    const auto found = cityIndex_.find(normalizedName(name));
    return found == cityIndex_.end() ? -1 : found->second;
}
const std::vector<City>& Graph::cities() const { return cities_; }
const std::vector<Road>& Graph::roads() const { return roads_; }
const City& Graph::city(int id) const { return cities_.at(static_cast<std::size_t>(id)); }
const Road& Graph::road(int id) const { return roads_.at(static_cast<std::size_t>(id)); }
std::vector<Neighbor> Graph::neighbors(int id) const {
    std::vector<Neighbor> result;
    if (id < 0 || static_cast<std::size_t>(id) >= adjacency_.size()) return result;
    for (const Neighbor& neighbor : adjacency_[static_cast<std::size_t>(id)])
        if (!roads_[static_cast<std::size_t>(neighbor.road)].blocked) result.push_back(neighbor);
    return result;
}
void Graph::rebuildAdjacency() {
    adjacency_.assign(cities_.size(), {});
    for (std::size_t i = 0; i < roads_.size(); ++i) {
        const Road& entry = roads_[i];
        adjacency_[static_cast<std::size_t>(entry.from)].push_back(
            {entry.to, static_cast<int>(i)});
        adjacency_[static_cast<std::size_t>(entry.to)].push_back(
            {entry.from, static_cast<int>(i)});
    }
}
void Graph::rebuildCityIndex() {
    cityIndex_.clear();
    for (std::size_t i = 0; i < cities_.size(); ++i)
        cityIndex_[normalizedName(cities_[i].name)] = static_cast<int>(i);
}
int Graph::roadIdBetween(int a, int b) const {
    for (std::size_t i = 0; i < roads_.size(); ++i)
        if ((roads_[i].from == a && roads_[i].to == b) ||
            (roads_[i].from == b && roads_[i].to == a)) return static_cast<int>(i);
    return -1;
}
std::string Graph::trafficName(Traffic value) {
    switch (value) {
        case Traffic::Low: return "Low";
        case Traffic::Moderate: return "Moderate";
        case Traffic::Heavy: return "Heavy";
    }
    return "Moderate";
}
bool Graph::parseTraffic(const std::string& value, Traffic& traffic) {
    std::string normalized = value;
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    if (normalized == "low") traffic = Traffic::Low;
    else if (normalized == "moderate") traffic = Traffic::Moderate;
    else if (normalized == "heavy") traffic = Traffic::Heavy;
    else return false;
    return true;
}
