# Smart Route Finder

A modular C++17 terminal application demonstrating route planning over an
undirected Indian road-network graph, with Rajasthan as the primary region.
Distances, base travel times, tolls, reliability, road fuel factors, and traffic
levels are predefined illustrative data. Traffic is simulated and is **not**
live or verified navigation information.

## Features

- 30 Indian cities and an extensible, adjacency-list road network.
- Shortest, fastest, cheapest, eco-friendly, most reliable, and weighted
  balanced route selection.
- Dijkstra, coordinate-heuristic A*, Yen's loopless K-shortest paths,
  Bellman-Ford, Floyd-Warshall, and Kruskal with disjoint-set union.
- Ordered mandatory checkpoints, road closures/restoration, and editable
  simulated traffic.
- Mileage/fuel-price cost calculations, tolls, and reliability estimates.
- Route decision explanations showing the selected objective, simulated
  traffic mix, fuel use, fuel-condition factor, tolls, and optional comparison
  with an alternative route.
- Algorithm timing and work counters; timing is hardware- and
  dataset-dependent.
- CSV persistence for cities, roads, traffic, closure state, and search history.
- City/road listing and road add/update/remove operations with input validation.

## Build and run

From the project directory:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude main.cpp src/Graph.cpp src/Algorithms.cpp -o SmartRouteFinder
./SmartRouteFinder
```

On Windows, the same source can be built with MinGW:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude main.cpp src\Graph.cpp src\Algorithms.cpp -o SmartRouteFinder.exe
.\SmartRouteFinder.exe
```

The program creates `data/` and writes the built-in sample network to
`data/cities.csv` and `data/roads.csv` on first launch. Changes are saved
automatically. Search records are appended to `data/history.csv`. Run the app
from the project directory so it finds the data folder.

If GNU Make is installed, `make` builds the program and `make test` runs the
focused algorithm tests. Windows builds can execute the same compiler commands
directly if Make is unavailable.

## Project structure

```text
include/
  Algorithms.h       Route, optimization, and algorithm interfaces
  Graph.h            City, road, and graph interfaces
src/
  Algorithms.cpp     Pathfinding, metrics, and spanning-tree algorithms
  Graph.cpp          Graph validation, sample data, and CSV persistence
tests/
  test_algorithms.cpp
main.cpp             Terminal menus, prompts, and output
data/                Created on first run; persistent CSV files
Makefile
README.md
```

## DSA and optimization details

- **Dijkstra:** priority queue, nonnegative selected edge cost, predecessor
  tracking, and path reconstruction.
- **A\*:** uses great-circle distance between city coordinates, scaled by the
  lowest road-distance/geographic-distance ratio in the network. This scaling
  keeps the heuristic a lower bound even for added short roads; it remains
  consistent under the triangle inequality.
- **Yen:** repeatedly removes spur edges and earlier path vertices to produce
  distinct loopless alternatives, ordered by distance.
- **Bellman-Ford:** relaxes both directions of each open road, supports a
  supplied cost callback (including negative costs), and checks for negative
  cycles. Actual road distances remain positive.
- **Floyd-Warshall:** computes all-pairs shortest distance and leaves
  disconnected pairs at infinity.
- **Kruskal:** sorts open roads by distance and uses a path-compressed,
  union-by-rank disjoint-set to return a minimum spanning forest when the graph
  is disconnected.

Traffic multipliers are 1.00 (Low), 1.20 (Moderate), and 1.55 (Heavy).
Cheapest routes minimize fuel cost plus tolls; eco-friendly routes minimize
distance multiplied by each road's illustrative fuel-condition factor.
Reliability minimizes the sum of `-log(reliability / 100)`, equivalent to
maximizing the product of road reliability values. Balanced mode normalizes
user weights to sum to one and combines distance/1000, estimated time/60,
expense/1000, and unreliability (`1 - reliability/100`). Fuel cost is
`distance / mileage * price`; total expense adds tolls. Road fuel-condition
factors are used as an illustrative eco-route proxy, not to alter this stated
fuel-cost formula. Route reliability is the product of road reliability
probabilities.

The A* heuristic applies to shortest distance. Other optimization modes use
Dijkstra with their corresponding additive edge-cost functions.

## OOP and error handling

`Graph` encapsulates city and road data and validation. `Route` and related
records carry algorithm results; free algorithm functions separate pathfinding
from terminal I/O and data persistence. The program uses composition, structs,
enumerations, and STL containers without adding artificial inheritance.
Malformed numeric inputs, unknown cities, duplicate roads/cities, invalid
weights, unreachable endpoints, and file failures are reported rather than
silently treated as successful results.

## Example session

```text
SMART ROUTE FINDER SYSTEM
INDIAN ROAD NETWORK (DEMO DATA)
Choose an option (1-19): 3
Source city: Jaipur
Destination city: Udaipur
Vehicle mileage (km/litre, > 0): 15
Fuel price (Rs/litre, >= 0): 105
Jaipur -> Udaipur
Distance: 395.0 km | Estimated time: 468.0 min | Fuel: 26.3 L
Fuel cost: Rs 2765.00 | Tolls: Rs 260.00 | Total: Rs 3025.00
Why this route was selected (Shortest):
- It has the lowest total distance under the selected distance objective.
- Simulated traffic ... (not live traffic)
```

Exact chosen routes and formatting depend on persistent user edits and
simulated traffic settings.

## Limitations and future work

The graph stores undirected road references in per-city adjacency lists and
uses an unordered city-name index; names are normalized to prevent duplicate
city entries.

The road network is illustrative, travel estimates are static except for the
user-adjustable traffic multiplier, and the reliability/fuel factors are
demonstration values. No turn-by-turn navigation, live services, road geometry,
or vehicle-specific model is included. Useful extensions include richer
regional data, a proper CSV-escaping library, profiles for vehicle types,
additional road constraints, and automated benchmarks on larger graphs.
