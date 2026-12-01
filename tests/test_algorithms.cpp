#include "Algorithms.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>

#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif

int main() {
    Graph graph;
    const int a = graph.addCity({"A", 26.0, 75.0});
    const int b = graph.addCity({"B", 26.2, 75.2});
    const int c = graph.addCity({"C", 26.4, 75.4});
    const int isolated = graph.addCity({"Isolated", 29.0, 79.0});
    assert(a == 0 && b == 1 && c == 2 && isolated == 3);
    assert(graph.addCity({"  a ", 0, 0}) == -1);
    assert(graph.addRoad({a, b, 5, 10, 4, 95, 1, Traffic::Low, false}));
    assert(graph.addRoad({b, c, 5, 10, 3, 90, 1.1, Traffic::Moderate, false}));
    assert(graph.addRoad({a, c, 20, 15, 0, 99, 0.9, Traffic::Heavy, false}));
    assert(!graph.addRoad({a, b, 7, 10, 0, 90, 1, Traffic::Low, false}));
    assert(graph.neighbors(a).size() == 2);
    assert(graph.addCity({"A", 0, 0}) == -1);

    RouteOptions options;
    options.mileageKmPerLitre = 10;
    options.fuelPricePerLitre = 100;
    Route shortest;
    assert(findRoute(graph, a, c, RouteMode::Shortest, options, shortest));
    assert(shortest.cities.size() == 3);
    assert(std::abs(shortest.distanceKm - 10) < 1e-9);
    assert(std::abs(shortest.toll - 7) < 1e-9);
    assert(std::abs(shortest.fuelLitres - 1) < 1e-9);
    assert(std::abs(shortest.fuelCost - 100) < 1e-9);
    assert(std::abs(shortest.reliability - 85.5) < 1e-9);

    Route checkpointRoute;
    assert(findRoute(graph, a, c, RouteMode::Shortest, options, checkpointRoute, {b}));
    assert(checkpointRoute.cities == shortest.cities);
    assert(!findRoute(graph, a, isolated, RouteMode::Shortest, options, checkpointRoute));

    Route astar;
    assert(findShortestByAStar(graph, a, c, astar));
    assert(std::abs(astar.distanceKm - shortest.distanceKm) < 1e-9);

    const std::vector<Route> alternatives = yenKShortest(graph, a, c, 3);
    assert(alternatives.size() == 2);
    assert(alternatives[0].cities != alternatives[1].cities);
    assert(alternatives[0].distanceKm < alternatives[1].distanceKm);

    bool negativeCycle = false;
    Route bellman;
    assert(findBellmanFord(graph, a, c,
        [](const Road& road) { return road.distanceKm; }, bellman, negativeCycle));
    assert(!negativeCycle);
    assert(std::abs(bellman.distanceKm - shortest.distanceKm) < 1e-9);
    assert(!findBellmanFord(graph, a, c,
        [](const Road&) { return -1.0; }, bellman, negativeCycle));
    assert(negativeCycle);

    const auto allPairs = floydWarshall(graph);
    assert(std::abs(allPairs[a][c] - 10) < 1e-9);
    assert(!std::isfinite(allPairs[a][isolated]));

    const Forest forest = kruskal(graph);
    assert(forest.roadIds.size() == 2);
    assert(forest.components == 2);
    assert(std::abs(forest.totalDistanceKm - 10) < 1e-9);

    const int roadAB = graph.roadIdBetween(a, b);
    assert(graph.setBlocked(roadAB, true));
    assert(graph.neighbors(a).size() == 1);
    Route blocked;
    assert(findRoute(graph, a, c, RouteMode::Shortest, options, blocked));
    assert(std::abs(blocked.distanceKm - 20) < 1e-9);
    assert(graph.setBlocked(roadAB, false));
    assert(graph.neighbors(a).size() == 2);
    assert(graph.setTraffic(graph.roadIdBetween(a, c), Traffic::Low));
    Route fastest;
    assert(findRoute(graph, a, c, RouteMode::Fastest, options, fastest));
    assert(fastest.cities.size() == 2);
    assert(graph.setBlocked(roadAB, true));

    const std::string testDirectory = "route_finder_test_data";
    assert(graph.save(testDirectory));
    Graph loaded;
    assert(loaded.loadOrCreate(testDirectory));
    assert(loaded.cities().size() == graph.cities().size());
    assert(loaded.roads().size() == graph.roads().size());
    assert(loaded.road(loaded.roadIdBetween(a, b)).blocked);
    assert(loaded.road(loaded.roadIdBetween(a, c)).traffic == Traffic::Low);
    std::remove((testDirectory + "/cities.csv").c_str());
    std::remove((testDirectory + "/roads.csv").c_str());
#ifdef _WIN32
    _rmdir(testDirectory.c_str());
#else
    rmdir(testDirectory.c_str());
#endif

    std::cout << "All route-finder algorithm tests passed.\n";
}
