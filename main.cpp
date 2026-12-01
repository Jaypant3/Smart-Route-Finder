#include "Algorithms.h"

#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {
const std::string kDataDirectory = "data";

bool readLine(const std::string& prompt, std::string& value) {
    std::cout << prompt;
    return static_cast<bool>(std::getline(std::cin, value));
}

bool readNumber(const std::string& prompt, double& value, double minimum,
                double maximum = std::numeric_limits<double>::max()) {
    std::string line;
    if (!readLine(prompt, line)) return false;
    std::stringstream input(line);
    char extra = '\0';
    if (!(input >> value) || (input >> extra) || !std::isfinite(value) ||
        value < minimum || value > maximum) {
        std::cout << "Invalid number. Please enter a value from " << minimum
                  << " to " << maximum << ".\n";
        return false;
    }
    return true;
}

bool readInteger(const std::string& prompt, int& value, int minimum, int maximum) {
    double number;
    if (!readNumber(prompt, number, minimum, maximum) || std::floor(number) != number)
        return false;
    value = static_cast<int>(number);
    return true;
}

bool readCityId(const Graph& graph, const std::string& prompt, int& id) {
    std::string name;
    if (!readLine(prompt, name)) return false;
    id = graph.cityId(name);
    if (id < 0) std::cout << "Unknown city: " << name << ". Use the exact city name shown in the list.\n";
    return id >= 0;
}

bool readRouteOptions(RouteOptions& options) {
    double mileage, price;
    if (!readNumber("Vehicle mileage (km/litre, > 0): ", mileage, 0.1, 200)) return false;
    if (!readNumber("Fuel price (Rs/litre, >= 0): ", price, 0, 100000)) return false;
    options.mileageKmPerLitre = mileage;
    options.fuelPricePerLitre = price;
    return true;
}

void printCities(const Graph& graph) {
    std::cout << "\nAvailable cities (" << graph.cities().size() << "):\n";
    for (std::size_t i = 0; i < graph.cities().size(); ++i)
        std::cout << std::setw(2) << i << ". " << graph.city(static_cast<int>(i)).name << '\n';
}

void printRoads(const Graph& graph) {
    std::cout << "\nRoad network (" << graph.roads().size() << " roads; "
                 "distances/traffic are predefined demonstration data):\n";
    std::cout << std::left << std::setw(4) << "ID" << std::setw(23) << "Route"
              << std::setw(12) << "Km" << std::setw(12) << "Base min"
              << std::setw(12) << "Toll Rs" << std::setw(13) << "Reliability"
              << std::setw(12) << "Traffic" << "Status\n";
    for (std::size_t i = 0; i < graph.roads().size(); ++i) {
        const Road& road = graph.road(static_cast<int>(i));
        std::cout << std::left << std::setw(4) << i
                  << std::setw(23) << (graph.city(road.from).name + " - " + graph.city(road.to).name)
                  << std::setw(12) << std::fixed << std::setprecision(1) << road.distanceKm
                  << std::setw(12) << road.baseMinutes << std::setw(12) << road.toll
                  << std::setw(13) << (std::to_string(static_cast<int>(road.reliability)) + "%")
                  << std::setw(12) << Graph::trafficName(road.traffic)
                  << (road.blocked ? "BLOCKED" : "Open") << '\n';
    }
}

void printRoute(const Graph& graph, const Route& route, const std::string& heading) {
    std::cout << "\n" << heading << "\n";
    if (route.cities.empty()) {
        std::cout << "No route found.\n";
        return;
    }
    for (std::size_t i = 0; i < route.cities.size(); ++i) {
        if (i) std::cout << " -> ";
        std::cout << graph.city(route.cities[i]).name;
    }
    std::cout << "\nDistance: " << std::fixed << std::setprecision(1) << route.distanceKm << " km"
              << " | Estimated time: " << route.minutes << " min"
              << " | Fuel: " << route.fuelLitres << " L"
              << " | Fuel cost: Rs " << std::setprecision(2) << route.fuelCost
              << " | Tolls: Rs " << route.toll << " | Total: Rs " << route.expense
              << " | Reliability: " << std::setprecision(1) << route.reliability << "%\n";
}

void appendHistory(const Graph& graph, int source, int destination, RouteMode mode,
                   const Route& route) {
    const std::string path = kDataDirectory + "/history.csv";
    std::ofstream output(path, std::ios::app);
    if (!output) {
        std::cout << "Could not write search history.\n";
        return;
    }
    if (output.tellp() == 0)
        output << "source,destination,mode,path,distance_km,estimated_cost_rs\n";
    output << graph.city(source).name << ',' << graph.city(destination).name << ','
           << modeName(mode) << ",\"";
    for (std::size_t i = 0; i < route.cities.size(); ++i) {
        if (i) output << " -> ";
        output << graph.city(route.cities[i]).name;
    }
    output << "\"," << std::fixed << std::setprecision(1) << route.distanceKm
           << ',' << std::setprecision(2) << route.expense << '\n';
    if (!output.good()) std::cout << "ERROR: Search history could not be fully written.\n";
}

void printHistory() {
    std::ifstream input(kDataDirectory + "/history.csv");
    if (!input) {
        std::cout << "No search history yet.\n";
        return;
    }
    std::string line;
    std::getline(input, line);
    std::cout << "\nPrevious searches:\n";
    bool any = false;
    while (std::getline(input, line)) {
        std::cout << line << '\n';
        any = true;
    }
    if (!any) std::cout << "No search history yet.\n";
}

bool persist(const Graph& graph) {
    if (!graph.save(kDataDirectory)) {
        std::cout << "ERROR: Could not save cities/roads under " << kDataDirectory << ".\n";
        return false;
    }
    return true;
}

bool readRoadFields(int from, int to, Road& road) {
    road.from = from;
    road.to = to;
    if (!readNumber("Distance in km: ", road.distanceKm, 0.1, 100000) ||
        !readNumber("Base travel time in minutes: ", road.baseMinutes, 0.1, 1000000) ||
        !readNumber("Toll charges in Rs: ", road.toll, 0, 10000000) ||
        !readNumber("Reliability (0-100): ", road.reliability, 0, 100) ||
        !readNumber("Fuel-condition factor (> 0; normal road = 1): ", road.fuelFactor, 0.1, 10))
        return false;
    std::string traffic;
    if (!readLine("Traffic (Low/Moderate/Heavy): ", traffic) ||
        !Graph::parseTraffic(traffic, road.traffic)) {
        std::cout << "Invalid traffic condition.\n";
        return false;
    }
    road.blocked = false;
    return true;
}

void runSearch(Graph& graph, RouteMode mode, bool checkpoints = false) {
    int source, destination;
    if (!readCityId(graph, "Source city: ", source) ||
        !readCityId(graph, "Destination city: ", destination)) return;
    std::vector<int> stops;
    if (checkpoints) {
        int count;
        if (!readInteger("Number of ordered checkpoints (0-10): ", count, 0, 10)) return;
        for (int i = 0; i < count; ++i) {
            int checkpoint;
            if (!readCityId(graph, "Checkpoint " + std::to_string(i + 1) + ": ", checkpoint)) return;
            stops.push_back(checkpoint);
        }
    }
    RouteOptions options;
    if (!readRouteOptions(options)) return;
    if (mode == RouteMode::Balanced) {
        std::cout << "Balanced weights (each >= 0; values are normalized to sum to 1).\n";
        if (!readNumber("Distance weight: ", options.weightDistance, 0, 1) ||
            !readNumber("Time weight: ", options.weightTime, 0, 1) ||
            !readNumber("Expense weight: ", options.weightExpense, 0, 1) ||
            !readNumber("Reliability weight: ", options.weightReliability, 0, 1)) return;
        const double total = options.weightDistance + options.weightTime +
                             options.weightExpense + options.weightReliability;
        if (total <= 0) {
            std::cout << "At least one weight must be greater than zero.\n";
            return;
        }
        options.weightDistance /= total;
        options.weightTime /= total;
        options.weightExpense /= total;
        options.weightReliability /= total;
    }
    Route route;
    if (!findRoute(graph, source, destination, mode, options, route, stops)) {
        std::cout << "No valid route found. Checkpoints must be reachable and distinct in order.\n";
        return;
    }
    printRoute(graph, route, modeName(mode) + " route");
    explainRoute(graph, route, mode, options);
    appendHistory(graph, source, destination, mode, route);
}

void alternativeRoutes(Graph& graph) {
    int source, destination;
    if (!readCityId(graph, "Source city: ", source) ||
        !readCityId(graph, "Destination city: ", destination)) return;
    RouteOptions options;
    if (!readRouteOptions(options)) return;
    const std::vector<Route> routes = yenKShortest(graph, source, destination, 3, options);
    if (routes.empty()) {
        std::cout << "No route found.\n";
        return;
    }
    for (std::size_t i = 0; i < routes.size(); ++i)
        printRoute(graph, routes[i], "Alternative " + std::to_string(i + 1));
    appendHistory(graph, source, destination, RouteMode::Shortest, routes.front());
    explainRoute(graph, routes.front(), RouteMode::Shortest, options,
                 routes.size() > 1 ? &routes[1] : nullptr);
}

void manageRoads(Graph& graph) {
    std::cout << "\n1. Add city  2. Add road  3. Update road  4. Remove road\n";
    int choice;
    if (!readInteger("Select: ", choice, 1, 4)) return;
    if (choice == 1) {
        City city;
        if (!readLine("New city name: ", city.name) || city.name.empty() ||
            city.name.find(',') != std::string::npos) {
            std::cout << "City name must be nonempty and cannot contain commas.\n";
            return;
        }
        if (!readNumber("Latitude (-90 to 90): ", city.latitude, -90, 90) ||
            !readNumber("Longitude (-180 to 180): ", city.longitude, -180, 180)) return;
        if (graph.addCity(city) < 0) std::cout << "City already exists or name is invalid.\n";
        else if (persist(graph)) std::cout << "City added.\n";
    } else if (choice == 2) {
        int from, to;
        if (!readCityId(graph, "First city: ", from) || !readCityId(graph, "Second city: ", to)) return;
        Road road;
        if (!readRoadFields(from, to, road)) return;
        if (!graph.addRoad(road)) std::cout << "Road invalid or a connection between these cities already exists.\n";
        else if (persist(graph)) std::cout << "Road added.\n";
    } else {
        printRoads(graph);
        int id;
        if (!readInteger("Road ID: ", id, 0, static_cast<int>(graph.roads().size()) - 1)) return;
        if (choice == 4) {
            if (graph.removeRoad(id) && persist(graph)) std::cout << "Road removed.\n";
        } else {
            Road updated = graph.road(id);
            const bool wasBlocked = updated.blocked;
            if (!readRoadFields(updated.from, updated.to, updated)) return;
            updated.blocked = wasBlocked;
            if (!graph.updateRoad(id, updated)) std::cout << "Road update rejected.\n";
            else if (persist(graph)) std::cout << "Road updated.\n";
        }
    }
}

void blockRestore(Graph& graph) {
    printRoads(graph);
    int id;
    if (!readInteger("Road ID to change: ", id, 0, static_cast<int>(graph.roads().size()) - 1)) return;
    std::cout << "1. Block  2. Restore\n";
    int choice;
    if (!readInteger("Select: ", choice, 1, 2)) return;
    graph.setBlocked(id, choice == 1);
    if (persist(graph)) std::cout << "Road is now " << (choice == 1 ? "blocked" : "open")
                                  << "; subsequent searches recalculate automatically.\n";
}

void changeTraffic(Graph& graph) {
    printRoads(graph);
    int id;
    if (!readInteger("Road ID: ", id, 0, static_cast<int>(graph.roads().size()) - 1)) return;
    std::string text;
    Traffic traffic;
    if (!readLine("New traffic (Low/Moderate/Heavy): ", text) ||
        !Graph::parseTraffic(text, traffic)) {
        std::cout << "Invalid traffic setting.\n";
        return;
    }
    graph.setTraffic(id, traffic);
    if (persist(graph)) std::cout << "Simulated traffic updated. Fastest routes use the new estimate.\n";
}

void costCalculator(Graph& graph) {
    int source, destination;
    if (!readCityId(graph, "Source city: ", source) ||
        !readCityId(graph, "Destination city: ", destination)) return;
    RouteOptions options;
    if (!readRouteOptions(options)) return;
    const std::vector<Route> routes = yenKShortest(graph, source, destination, 3, options);
    if (routes.empty()) {
        std::cout << "No route found.\n";
        return;
    }
    for (std::size_t i = 0; i < routes.size(); ++i) {
        Route route = routes[i];
        route.fuelLitres = route.distanceKm / options.mileageKmPerLitre;
        route.fuelCost = route.fuelLitres * options.fuelPricePerLitre;
        route.toll = 0;
        for (int id : route.roads) route.toll += graph.road(id).toll;
        route.expense = route.fuelCost + route.toll;
        printRoute(graph, route, "Cost comparison route " + std::to_string(i + 1));
    }
    std::cout << "Fuel = distance x road fuel factor / mileage x fuel price; total = fuel + toll.\n";
}

void compareAlgorithms(Graph& graph) {
    int source, destination;
    if (!readCityId(graph, "Source city: ", source) ||
        !readCityId(graph, "Destination city: ", destination)) return;
    Route dijkstraRoute, astarRoute, bellmanRoute;
    RouteOptions options;
    bool negativeCycle = false;
    const auto startD = std::chrono::steady_clock::now();
    const bool dijkstraFound = findRoute(graph, source, destination, RouteMode::Shortest,
                                         options, dijkstraRoute);
    const auto endD = std::chrono::steady_clock::now();
    const double dijkstraMs = std::chrono::duration<double, std::milli>(endD - startD).count();
    const bool astarFound = findShortestByAStar(graph, source, destination, astarRoute);
    const bool bellmanFound = findBellmanFord(graph, source, destination,
        [](const Road& road) { return road.distanceKm; }, bellmanRoute, negativeCycle);
    std::cout << "\nAlgorithm comparison (same endpoints and distance objective):\n";
    std::cout << std::left << std::setw(18) << "Algorithm" << std::setw(16) << "Time (ms)"
              << std::setw(18) << "Visited vertices" << std::setw(18) << "Processed edges"
              << "Distance (km)\n";
    if (dijkstraFound)
        std::cout << std::setw(18) << "Dijkstra" << std::setw(16) << dijkstraMs
                  << std::setw(18) << dijkstraRoute.visitedVertices
                  << std::setw(18) << dijkstraRoute.processedEdges << dijkstraRoute.distanceKm << '\n';
    if (astarFound)
        std::cout << std::setw(18) << "A*" << std::setw(16) << astarRoute.elapsedMs
                  << std::setw(18) << astarRoute.visitedVertices
                  << std::setw(18) << astarRoute.processedEdges << astarRoute.distanceKm << '\n';
    if (bellmanFound)
        std::cout << std::setw(18) << "Bellman-Ford" << std::setw(16) << bellmanRoute.elapsedMs
                  << std::setw(18) << bellmanRoute.visitedVertices
                  << std::setw(18) << bellmanRoute.processedEdges << bellmanRoute.distanceKm << '\n';
    else if (negativeCycle) std::cout << "Bellman-Ford detected a negative cycle.\n";
    if (!dijkstraFound && !astarFound && !bellmanFound) std::cout << "No route found.\n";
    std::cout << "Timings are hardware- and dataset-dependent; small graphs have noisy measurements.\n";
}

void showMst(const Graph& graph) {
    const Forest forest = kruskal(graph);
    std::cout << "\nKruskal minimum spanning forest (blocked roads excluded):\n";
    for (int id : forest.roadIds) {
        const Road& road = graph.road(id);
        std::cout << graph.city(road.from).name << " - " << graph.city(road.to).name
                  << " (" << road.distanceKm << " km)\n";
    }
    std::cout << "Total length: " << forest.totalDistanceKm << " km; connected components: "
              << forest.components << ".\n";
}

void showAllPairs(const Graph& graph) {
    const auto distances = floydWarshall(graph);
    std::cout << "\nAll-pairs shortest distance matrix (km; -- means unreachable):\n";
    std::cout << std::left << std::setw(18) << "";
    for (const City& city : graph.cities()) std::cout << std::setw(12) << city.name.substr(0, 10);
    std::cout << '\n';
    for (std::size_t i = 0; i < graph.cities().size(); ++i) {
        std::cout << std::left << std::setw(18) << graph.city(static_cast<int>(i)).name;
        for (double value : distances[i]) {
            if (std::isfinite(value)) std::cout << std::setw(12) << std::fixed << std::setprecision(0) << value;
            else std::cout << std::setw(12) << "--";
        }
        std::cout << '\n';
    }
}

void showBanner() {
    std::cout << "\n+------------------------------------------------------+\n"
                 "|              SMART ROUTE FINDER SYSTEM              |\n"
                 "|           INDIAN ROAD NETWORK (DEMO DATA)            |\n"
                 "+------------------------------------------------------+\n"
                 "Predefined illustrative distances and simulated traffic; not live navigation data.\n";
}

void showMenu() {
    std::cout << "\n1. View available cities\n"
                 "2. View complete road network\n"
                 "3. Find shortest route\n"
                 "4. Find top 3 alternative routes\n"
                 "5. Find fastest route\n"
                 "6. Find cheapest route\n"
                 "7. Find eco-friendly route\n"
                 "8. Find most reliable route\n"
                 "9. Find balanced optimal route\n"
                 "10. Block / restore a road\n"
                 "11. Simulate traffic conditions\n"
                 "12. Fuel and toll cost calculator\n"
                 "13. Checkpoint-based navigation\n"
                 "14. Add / update / remove cities and roads\n"
                 "15. Compare pathfinding algorithms\n"
                 "16. Generate minimum spanning tree\n"
                 "17. View all-pairs shortest distances\n"
                 "18. View search history\n"
                 "19. Exit\n";
}
}

int main() {
    Graph graph;
    if (!graph.loadOrCreate(kDataDirectory)) {
        std::cerr << "ERROR: Could not load or initialize the road-network data files.\n";
        return 1;
    }
    showBanner();
    std::string input;
    while (true) {
        showMenu();
        if (!readLine("Choose an option (1-19): ", input)) break;
        int choice = -1;
        std::stringstream parser(input);
        char extra = '\0';
        if (!(parser >> choice) || (parser >> extra) || choice < 1 || choice > 19) {
            std::cout << "Please enter a menu number from 1 to 19.\n";
            continue;
        }
        switch (choice) {
            case 1: printCities(graph); break;
            case 2: printRoads(graph); break;
            case 3: runSearch(graph, RouteMode::Shortest); break;
            case 4: alternativeRoutes(graph); break;
            case 5: runSearch(graph, RouteMode::Fastest); break;
            case 6: runSearch(graph, RouteMode::Cheapest); break;
            case 7: runSearch(graph, RouteMode::Eco); break;
            case 8: runSearch(graph, RouteMode::Reliable); break;
            case 9: runSearch(graph, RouteMode::Balanced); break;
            case 10: blockRestore(graph); break;
            case 11: changeTraffic(graph); break;
            case 12: costCalculator(graph); break;
            case 13: runSearch(graph, RouteMode::Shortest, true); break;
            case 14: manageRoads(graph); break;
            case 15: compareAlgorithms(graph); break;
            case 16: showMst(graph); break;
            case 17: showAllPairs(graph); break;
            case 18: printHistory(); break;
            case 19: std::cout << "Goodbye.\n"; return 0;
        }
    }
    std::cout << "\nInput closed. Goodbye.\n";
    return 0;
}
