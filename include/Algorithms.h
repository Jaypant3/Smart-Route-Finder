#pragma once

#include "Graph.h"

#include <functional>
#include <string>
#include <vector>

enum class RouteMode {
    Shortest,
    Fastest,
    Cheapest,
    Eco,
    Reliable,
    Balanced
};

struct RouteOptions {
    double mileageKmPerLitre = 15.0;
    double fuelPricePerLitre = 105.0;
    double weightDistance = 0.4;
    double weightTime = 0.3;
    double weightExpense = 0.2;
    double weightReliability = 0.1;
};

struct Route {
    std::vector<int> cities;
    std::vector<int> roads;
    double distanceKm = 0.0;
    double minutes = 0.0;
    double fuelLitres = 0.0;
    double fuelCost = 0.0;
    double toll = 0.0;
    double expense = 0.0;
    double reliability = 100.0;
    double objective = 0.0;
    std::size_t visitedVertices = 0;
    std::size_t processedEdges = 0;
    double elapsedMs = 0.0;
};

struct Forest {
    std::vector<int> roadIds;
    double totalDistanceKm = 0.0;
    int components = 0;
};

using EdgeCost = std::function<double(const Road&)>;

std::string modeName(RouteMode mode);
double trafficMultiplier(Traffic traffic);
double edgeCost(const Road& road, RouteMode mode, const RouteOptions& options);
bool findRoute(const Graph& graph, int source, int destination, RouteMode mode,
               const RouteOptions& options, Route& result,
               const std::vector<int>& checkpoints = {});
bool findShortestByAStar(const Graph& graph, int source, int destination, Route& result);
bool findBellmanFord(const Graph& graph, int source, int destination,
                     const EdgeCost& cost, Route& result, bool& negativeCycle);
std::vector<std::vector<double>> floydWarshall(const Graph& graph);
std::vector<Route> yenKShortest(const Graph& graph, int source, int destination, int k,
                                const RouteOptions& options = RouteOptions{});
Forest kruskal(const Graph& graph);
void explainRoute(const Graph& graph, const Route& route, RouteMode mode,
                  const RouteOptions& options, const Route* alternative = nullptr);
