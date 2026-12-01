#include "Algorithms.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <queue>
#include <set>
#include <unordered_set>

namespace {
constexpr double kInfinity = std::numeric_limits<double>::infinity();
constexpr double kEarthRadiusKm = 6371.0;

double radians(double degrees) { return degrees * 3.14159265358979323846 / 180.0; }

double straightLineKm(const City& a, const City& b) {
    const double lat1 = radians(a.latitude), lat2 = radians(b.latitude);
    const double dLat = lat2 - lat1, dLon = radians(b.longitude - a.longitude);
    const double h = std::sin(dLat / 2) * std::sin(dLat / 2) +
        std::cos(lat1) * std::cos(lat2) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2 * kEarthRadiusKm * std::asin(std::min(1.0, std::sqrt(h)));
}

bool validCity(const Graph& graph, int id) {
    return id >= 0 && static_cast<std::size_t>(id) < graph.cities().size();
}

bool validOptions(const RouteOptions& options) {
    const double weights[] = {options.weightDistance, options.weightTime,
                              options.weightExpense, options.weightReliability};
    double totalWeight = 0;
    for (double weight : weights) {
        if (!std::isfinite(weight) || weight < 0) return false;
        totalWeight += weight;
    }
    return std::isfinite(options.mileageKmPerLitre) &&
           options.mileageKmPerLitre > 0 &&
           std::isfinite(options.fuelPricePerLitre) &&
           options.fuelPricePerLitre >= 0 && totalWeight > 0;
}

struct SearchResult {
    bool found = false;
    std::vector<int> cities;
    std::vector<int> roads;
    std::size_t visited = 0;
    std::size_t processed = 0;
};

SearchResult dijkstra(const Graph& graph, int source, int destination,
                      const EdgeCost& cost, bool useHeuristic = false,
                      const std::set<int>& bannedRoads = {},
                      const std::set<int>& bannedCities = {},
                      double heuristicScale = 1.0) {
    SearchResult result;
    const std::size_t count = graph.cities().size();
    if (!validCity(graph, source) || !validCity(graph, destination) ||
        bannedCities.count(source) || bannedCities.count(destination)) return result;
    std::vector<double> distance(count, kInfinity);
    std::vector<int> previousCity(count, -1), previousRoad(count, -1);
    using Item = std::pair<double, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
    distance[source] = 0;
    queue.push({useHeuristic ? heuristicScale *
        straightLineKm(graph.city(source), graph.city(destination)) : 0, source});
    std::vector<bool> visited(count, false);
    while (!queue.empty()) {
        const int current = queue.top().second;
        queue.pop();
        if (visited[static_cast<std::size_t>(current)]) continue;
        visited[static_cast<std::size_t>(current)] = true;
        ++result.visited;
        if (current == destination) break;
        for (const Neighbor& neighbor : graph.neighbors(current)) {
            ++result.processed;
            if (bannedRoads.count(neighbor.road) || bannedCities.count(neighbor.city)) continue;
            const double weight = cost(graph.road(neighbor.road));
            if (!std::isfinite(weight) || weight < 0) continue;
            const double candidate = distance[static_cast<std::size_t>(current)] + weight;
            if (candidate + 1e-10 < distance[static_cast<std::size_t>(neighbor.city)]) {
                distance[static_cast<std::size_t>(neighbor.city)] = candidate;
                previousCity[static_cast<std::size_t>(neighbor.city)] = current;
                previousRoad[static_cast<std::size_t>(neighbor.city)] = neighbor.road;
                const double heuristic = useHeuristic ? heuristicScale *
                    straightLineKm(graph.city(neighbor.city), graph.city(destination)) : 0;
                queue.push({candidate + heuristic, neighbor.city});
            }
        }
    }
    if (!std::isfinite(distance[static_cast<std::size_t>(destination)])) return result;
    for (int current = destination; current != -1;
         current = previousCity[static_cast<std::size_t>(current)]) {
        result.cities.push_back(current);
        const int road = previousRoad[static_cast<std::size_t>(current)];
        if (road != -1) result.roads.push_back(road);
        if (current == source) break;
    }
    if (result.cities.empty() || result.cities.back() != source) return SearchResult{};
    std::reverse(result.cities.begin(), result.cities.end());
    std::reverse(result.roads.begin(), result.roads.end());
    result.found = true;
    return result;
}

void calculateMetrics(const Graph& graph, Route& route, const RouteOptions& options) {
    route.distanceKm = route.minutes = route.fuelLitres = route.fuelCost = route.toll = 0;
    route.reliability = 1.0;
    for (int id : route.roads) {
        const Road& road = graph.road(id);
        route.distanceKm += road.distanceKm;
        route.minutes += road.baseMinutes * trafficMultiplier(road.traffic);
        route.toll += road.toll;
        route.reliability *= std::max(0.0, road.reliability) / 100.0;
    }
    route.fuelLitres = route.distanceKm / options.mileageKmPerLitre;
    route.fuelCost = route.fuelLitres * options.fuelPricePerLitre;
    route.expense = route.fuelCost + route.toll;
    route.reliability *= 100.0;
}

Route fromSearch(const Graph& graph, const SearchResult& search, const RouteOptions& options) {
    Route route;
    route.cities = search.cities;
    route.roads = search.roads;
    route.visitedVertices = search.visited;
    route.processedEdges = search.processed;
    calculateMetrics(graph, route, options);
    return route;
}

struct DisjointSet {
    explicit DisjointSet(std::size_t size) : parent(size), rank(size, 0) {
        for (std::size_t i = 0; i < size; ++i) parent[i] = static_cast<int>(i);
    }
    int find(int value) {
        if (parent[static_cast<std::size_t>(value)] != value)
            parent[static_cast<std::size_t>(value)] = find(parent[static_cast<std::size_t>(value)]);
        return parent[static_cast<std::size_t>(value)];
    }
    bool unite(int a, int b) {
        a = find(a); b = find(b);
        if (a == b) return false;
        if (rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)]) std::swap(a, b);
        parent[static_cast<std::size_t>(b)] = a;
        if (rank[static_cast<std::size_t>(a)] == rank[static_cast<std::size_t>(b)])
            ++rank[static_cast<std::size_t>(a)];
        return true;
    }
    std::vector<int> parent;
    std::vector<int> rank;
};
}

std::string modeName(RouteMode mode) {
    switch (mode) {
        case RouteMode::Shortest: return "Shortest";
        case RouteMode::Fastest: return "Fastest";
        case RouteMode::Cheapest: return "Cheapest";
        case RouteMode::Eco: return "Eco-friendly";
        case RouteMode::Reliable: return "Most reliable";
        case RouteMode::Balanced: return "Balanced";
    }
    return "Unknown";
}

double trafficMultiplier(Traffic traffic) {
    switch (traffic) {
        case Traffic::Low: return 1.0;
        case Traffic::Moderate: return 1.2;
        case Traffic::Heavy: return 1.55;
    }
    return 1.2;
}

double edgeCost(const Road& road, RouteMode mode, const RouteOptions& options) {
    const double minutes = road.baseMinutes * trafficMultiplier(road.traffic);
    const double fuelCost = road.distanceKm / options.mileageKmPerLitre *
                            options.fuelPricePerLitre;
    switch (mode) {
        case RouteMode::Shortest: return road.distanceKm;
        case RouteMode::Fastest: return minutes;
        case RouteMode::Cheapest: return fuelCost + road.toll;
        case RouteMode::Eco: return road.distanceKm * road.fuelFactor;
        // The negative logarithm turns a product of reliabilities into a sum.
        case RouteMode::Reliable:
            return -std::log(std::max(road.reliability, 0.000001) / 100.0);
        // Scaling each dimension keeps the user weights comparable.
        case RouteMode::Balanced:
            return options.weightDistance * road.distanceKm / 1000.0 +
                   options.weightTime * minutes / 60.0 +
                   options.weightExpense * (fuelCost + road.toll) / 1000.0 +
                   options.weightReliability * (1.0 - road.reliability / 100.0);
    }
    return road.distanceKm;
}

bool findRoute(const Graph& graph, int source, int destination, RouteMode mode,
               const RouteOptions& options, Route& result,
               const std::vector<int>& checkpoints) {
    if (!validCity(graph, source) || !validCity(graph, destination) ||
        !validOptions(options)) return false;
    const auto cost = [&mode, &options](const Road& road) { return edgeCost(road, mode, options); };
    std::vector<int> stops;
    stops.push_back(source);
    for (int checkpoint : checkpoints) {
        if (!validCity(graph, checkpoint) || checkpoint == stops.back()) return false;
        stops.push_back(checkpoint);
    }
    if (destination == stops.back() && stops.size() > 1) return false;
    stops.push_back(destination);
    Route combined;
    for (std::size_t i = 1; i < stops.size(); ++i) {
        const SearchResult segment = dijkstra(graph, stops[i - 1], stops[i], cost);
        if (!segment.found) return false;
        if (combined.cities.empty()) combined.cities = segment.cities;
        else combined.cities.insert(combined.cities.end(), segment.cities.begin() + 1, segment.cities.end());
        combined.roads.insert(combined.roads.end(), segment.roads.begin(), segment.roads.end());
        combined.visitedVertices += segment.visited;
        combined.processedEdges += segment.processed;
    }
    calculateMetrics(graph, combined, options);
    combined.objective = 0;
    for (int id : combined.roads) combined.objective += cost(graph.road(id));
    result = std::move(combined);
    return true;
}

bool findShortestByAStar(const Graph& graph, int source, int destination, Route& result) {
    const auto begin = std::chrono::steady_clock::now();
    const RouteOptions options;
    // The global minimum ratio keeps straight-line distance admissible for every road.
    double heuristicScale = kInfinity;
    for (const Road& road : graph.roads()) {
        const double geographicDistance =
            straightLineKm(graph.city(road.from), graph.city(road.to));
        if (geographicDistance > 0)
            heuristicScale = std::min(heuristicScale, road.distanceKm / geographicDistance);
    }
    if (!std::isfinite(heuristicScale)) heuristicScale = 0;
    const SearchResult found = dijkstra(graph, source, destination,
        [](const Road& road) { return road.distanceKm; }, true, {}, {}, heuristicScale);
    if (!found.found) return false;
    result = fromSearch(graph, found, options);
    result.objective = result.distanceKm;
    const auto end = std::chrono::steady_clock::now();
    result.elapsedMs = std::chrono::duration<double, std::milli>(end - begin).count();
    return true;
}

bool findBellmanFord(const Graph& graph, int source, int destination,
                     const EdgeCost& cost, Route& result, bool& negativeCycle) {
    negativeCycle = false;
    if (!validCity(graph, source) || !validCity(graph, destination)) return false;
    const auto begin = std::chrono::steady_clock::now();
    const std::size_t count = graph.cities().size();
    std::vector<double> distance(count, kInfinity);
    std::vector<int> previousCity(count, -1), previousRoad(count, -1);
    distance[static_cast<std::size_t>(source)] = 0;
    std::size_t processed = 0;
    for (std::size_t iteration = 1; iteration < count; ++iteration) {
        bool changed = false;
        for (std::size_t id = 0; id < graph.roads().size(); ++id) {
            const Road& road = graph.road(static_cast<int>(id));
            if (road.blocked) continue;
            const double weight = cost(road);
            if (!std::isfinite(weight)) continue;
            ++processed;
            const int ends[2][2] = {{road.from, road.to}, {road.to, road.from}};
            for (const auto& end : ends) {
                const std::size_t from = static_cast<std::size_t>(end[0]);
                const std::size_t to = static_cast<std::size_t>(end[1]);
                if (std::isfinite(distance[from]) && distance[from] + weight < distance[to]) {
                    distance[to] = distance[from] + weight;
                    previousCity[to] = end[0];
                    previousRoad[to] = static_cast<int>(id);
                    changed = true;
                }
            }
        }
        if (!changed) break;
    }
    for (const Road& road : graph.roads()) {
        if (road.blocked) continue;
        const double weight = cost(road);
        if ((std::isfinite(distance[static_cast<std::size_t>(road.from)]) &&
             distance[static_cast<std::size_t>(road.from)] + weight <
             distance[static_cast<std::size_t>(road.to)]) ||
            (std::isfinite(distance[static_cast<std::size_t>(road.to)]) &&
             distance[static_cast<std::size_t>(road.to)] + weight <
             distance[static_cast<std::size_t>(road.from)])) {
            negativeCycle = true;
            return false;
        }
    }
    if (!std::isfinite(distance[static_cast<std::size_t>(destination)])) return false;
    SearchResult search;
    search.found = true;
    search.processed = processed;
    search.visited = static_cast<std::size_t>(std::count_if(
        distance.begin(), distance.end(), [](double value) { return std::isfinite(value); }));
    for (int current = destination; current != -1;
         current = previousCity[static_cast<std::size_t>(current)]) {
        search.cities.push_back(current);
        if (previousRoad[static_cast<std::size_t>(current)] != -1)
            search.roads.push_back(previousRoad[static_cast<std::size_t>(current)]);
        if (current == source) break;
    }
    if (search.cities.back() != source) return false;
    std::reverse(search.cities.begin(), search.cities.end());
    std::reverse(search.roads.begin(), search.roads.end());
    result = fromSearch(graph, search, RouteOptions{});
    result.objective = distance[static_cast<std::size_t>(destination)];
    const auto end = std::chrono::steady_clock::now();
    result.elapsedMs = std::chrono::duration<double, std::milli>(end - begin).count();
    return true;
}

std::vector<std::vector<double>> floydWarshall(const Graph& graph) {
    const std::size_t count = graph.cities().size();
    std::vector<std::vector<double>> distance(count, std::vector<double>(count, kInfinity));
    for (std::size_t i = 0; i < count; ++i) distance[i][i] = 0;
    for (const Road& road : graph.roads()) {
        if (road.blocked) continue;
        distance[static_cast<std::size_t>(road.from)][static_cast<std::size_t>(road.to)] =
            std::min(distance[static_cast<std::size_t>(road.from)][static_cast<std::size_t>(road.to)],
                     road.distanceKm);
        distance[static_cast<std::size_t>(road.to)][static_cast<std::size_t>(road.from)] =
            std::min(distance[static_cast<std::size_t>(road.to)][static_cast<std::size_t>(road.from)],
                     road.distanceKm);
    }
    for (std::size_t k = 0; k < count; ++k)
        for (std::size_t i = 0; i < count; ++i) {
            if (!std::isfinite(distance[i][k])) continue;
            for (std::size_t j = 0; j < count; ++j) {
                if (std::isfinite(distance[k][j]))
                    distance[i][j] = std::min(distance[i][j], distance[i][k] + distance[k][j]);
            }
        }
    return distance;
}

std::vector<Route> yenKShortest(const Graph& graph, int source, int destination, int k,
                                const RouteOptions& options) {
    std::vector<Route> routes;
    if (k <= 0 || !validCity(graph, source) || !validCity(graph, destination) ||
        !validOptions(options)) return routes;
    const auto distanceCost = [](const Road& road) { return road.distanceKm; };
    const SearchResult initial = dijkstra(graph, source, destination, distanceCost);
    if (!initial.found) return routes;
    routes.push_back(fromSearch(graph, initial, options));
    std::vector<Route> candidates;
    std::set<std::vector<int>> knownPaths;
    knownPaths.insert(initial.cities);
    for (int iteration = 1; iteration < k; ++iteration) {
        const Route& previous = routes.back();
        for (std::size_t spurIndex = 0; spurIndex + 1 < previous.cities.size(); ++spurIndex) {
            std::vector<int> rootCities(previous.cities.begin(),
                                        previous.cities.begin() + static_cast<std::ptrdiff_t>(spurIndex + 1));
            std::vector<int> rootRoads(previous.roads.begin(),
                                       previous.roads.begin() + static_cast<std::ptrdiff_t>(spurIndex));
            std::set<int> bannedRoads;
            // Ban accepted paths' next edge and prior root vertices to get a new loopless spur.
            for (const Route& route : routes) {
                if (route.cities.size() > spurIndex + 1 &&
                    std::equal(rootCities.begin(), rootCities.end(), route.cities.begin()))
                    bannedRoads.insert(route.roads[spurIndex]);
            }
            std::set<int> bannedCities(rootCities.begin(), rootCities.end() - 1);
            const SearchResult spur = dijkstra(graph, rootCities.back(), destination,
                                               distanceCost, false, bannedRoads, bannedCities);
            if (!spur.found) continue;
            Route candidate;
            candidate.cities = rootCities;
            candidate.cities.insert(candidate.cities.end(), spur.cities.begin() + 1, spur.cities.end());
            candidate.roads = rootRoads;
            candidate.roads.insert(candidate.roads.end(), spur.roads.begin(), spur.roads.end());
            if (!knownPaths.insert(candidate.cities).second) continue;
            calculateMetrics(graph, candidate, options);
            candidate.objective = candidate.distanceKm;
            candidates.push_back(std::move(candidate));
        }
        if (candidates.empty()) break;
        const auto best = std::min_element(candidates.begin(), candidates.end(),
            [](const Route& a, const Route& b) { return a.distanceKm < b.distanceKm; });
        routes.push_back(*best);
        candidates.erase(best);
    }
    return routes;
}

Forest kruskal(const Graph& graph) {
    Forest result;
    DisjointSet sets(graph.cities().size());
    std::vector<int> ids;
    for (std::size_t i = 0; i < graph.roads().size(); ++i)
        if (!graph.road(static_cast<int>(i)).blocked) ids.push_back(static_cast<int>(i));
    std::sort(ids.begin(), ids.end(), [&graph](int a, int b) {
        return graph.road(a).distanceKm < graph.road(b).distanceKm;
    });
    result.components = static_cast<int>(graph.cities().size());
    for (int id : ids) {
        const Road& road = graph.road(id);
        if (sets.unite(road.from, road.to)) {
            result.roadIds.push_back(id);
            result.totalDistanceKm += road.distanceKm;
            --result.components;
        }
    }
    return result;
}

void explainRoute(const Graph& graph, const Route& route, RouteMode mode,
                  const RouteOptions&, const Route* alternative) {
    std::cout << "\nWhy this route was selected (" << modeName(mode) << "):\n";
    switch (mode) {
        case RouteMode::Shortest:
            std::cout << "- It has the lowest total distance under the selected distance objective.\n";
            break;
        case RouteMode::Fastest:
            std::cout << "- It minimizes estimated minutes after applying simulated traffic multipliers.\n";
            break;
        case RouteMode::Cheapest:
            std::cout << "- It minimizes estimated fuel expense plus toll charges.\n";
            break;
        case RouteMode::Eco:
            std::cout << "- It minimizes estimated fuel use, including road fuel-condition factors.\n";
            break;
        case RouteMode::Reliable:
            std::cout << "- It maximizes the product of road reliability probabilities.\n";
            break;
        case RouteMode::Balanced:
            std::cout << "- It minimizes the weighted combination of normalized distance, time, expense, and unreliability.\n";
            break;
    }
    int lowTraffic = 0, moderateTraffic = 0, heavyTraffic = 0;
    double roadFuelUnits = 0;
    for (int id : route.roads) {
        const Road& road = graph.road(id);
        roadFuelUnits += road.distanceKm * road.fuelFactor;
        if (road.traffic == Traffic::Low) ++lowTraffic;
        else if (road.traffic == Traffic::Heavy) ++heavyTraffic;
        else ++moderateTraffic;
    }
    std::cout << "- Simulated traffic on its " << route.roads.size() << " roads: "
              << lowTraffic << " low, " << moderateTraffic << " moderate, "
              << heavyTraffic << " heavy.\n";
    std::cout << "- Estimated fuel use: " << std::fixed << std::setprecision(1)
              << route.fuelLitres << " L; fuel-condition units: " << roadFuelUnits
              << "; tolls: Rs " << std::setprecision(2) << route.toll << ".\n";
    if (alternative) {
        std::cout << "- Against the comparison route, this route is "
                  << std::showpos << std::setprecision(1)
                  << (alternative->distanceKm - route.distanceKm) << " km shorter, "
                  << (alternative->minutes - route.minutes) << " minutes faster, and saves Rs "
                  << (alternative->expense - route.expense) << " estimated expense."
                  << std::noshowpos << "\n";
        std::cout << "  (Positive values indicate savings; this comparison does not imply it wins every metric.)\n";
    }
}
