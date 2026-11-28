const MAPTILER_KEY = "M3m8Y3P6x5CRUobJ7qH4";

const API = "http://localhost:9090/graph";

let map;
let routeLayer = null;
let realSourceLocation = null;
let realDestinationLocation = null;
const placeMarkers = { Source: null, Destination: null };

const locations = {
    "Bhugaon":      [18.500008, 73.750112],
    "Kothrud":      [ 18.507262, 73.805668],
    "Swargate":     [18.500495, 73.852904],
    "VIT College":  [18.463770, 73.868207],
    "Katraj":       [18.453679, 73.856320],
    "Shivajinagar": [18.532591, 73.851311]
};

function $(id) {
    return document.getElementById(id);
}

function escapeHtml(text) {
    return String(text)
        .replace(/&/g, "&amp;")
        .replace(/</g, "&lt;")
        .replace(/>/g, "&gt;")
        .replace(/"/g, "&quot;");
}

function pathChips(list) {
    return '<div class="path-display">' +
        list.map(function (name) {
            return '<span class="chip">' + escapeHtml(name) + "</span>";
        }).join('<span class="arrow">→</span>') +
        "</div>";
}

function showError(box, title, message) {
    box.classList.add("error");
    box.innerHTML = "<h3>" + escapeHtml(title) + "</h3><p>" +
        escapeHtml(message) + "</p>";
}

function clearError(box) {
    box.classList.remove("error");
}

async function callApi(endpoint) {
    const response = await fetch(API + endpoint);

    if (!response.ok) {
        throw new Error("Server error: " + response.status);
    }

    const data = await response.json();

    if (data.success === false) {
        throw new Error(data.message || "Request failed");
    }
    return data;
}

function initializeMap() {
    map = L.map("map").setView([18.5350, 73.8650], 12);

    if (MAPTILER_KEY !== "") {
        L.tileLayer("https://api.maptiler.com/maps/streets-v2/{z}/{x}/{y}.png?key=" + MAPTILER_KEY, {
            attribution: "&copy; MapTiler &copy; OpenStreetMap contributors",
            maxZoom: 20
        }).addTo(map);
    } else {
        L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
            attribution: "&copy; OpenStreetMap contributors",
            maxZoom: 19
        }).addTo(map);
    }

}

function clearRoute() {
    if (routeLayer) {
        map.removeLayer(routeLayer);
    }
    routeLayer = L.layerGroup().addTo(map);
}

function addPlaceMarker(latLng, label, fill) {
    L.circleMarker(latLng, {
        radius: 9,
        color: "#134e4a",
        fillColor: fill,
        fillOpacity: 1,
        weight: 3
    })
    .bindTooltip(label, { permanent: true, direction: "top", offset: [0, -8] })
    .addTo(routeLayer);
}

async function drawShortestRoute(path) {
    clearRoute();

    const points = path
        .filter(function (name) { return locations[name]; })
        .map(function (name) { return locations[name]; });

    if (points.length < 2) return null;

    let latLngs = points;
    let roadInfo = null;

    try {
        const coordinateString = points.map(function (p) {
            return p[1] + "," + p[0];
        }).join(";");

        const response = await fetch(
            "https://router.project-osrm.org/route/v1/driving/" +
            coordinateString + "?overview=full&geometries=geojson"
        );

        const data = await response.json();

        if (data.code === "Ok" && data.routes.length > 0) {
            const route = data.routes[0];
            latLngs = route.geometry.coordinates.map(function (c) { return [c[1], c[0]]; });
            roadInfo = {
                distance: route.distance / 1000,
                duration: Math.round(route.duration / 60)
            };
        }
    } catch (error) {
        console.error(error);
    }

    const line = L.polyline(latLngs, {
        color: "#f97316",
        weight: 7,
        opacity: 0.95
    }).addTo(routeLayer);

    path.forEach(function (name, index) {
        if (locations[name]) {
            addPlaceMarker(locations[name], name,
                index === 0 ? "#115e59" : (index === path.length - 1 ? "#f97316" : "#14b8a6"));
        }
    });

    map.fitBounds(line.getBounds(), { padding: [60, 60] });

    return roadInfo;
}

const pageTitles = {
    dashboard:  "Dashboard",
    route:      "Dijkstra Route",
    bfs:        "BFS Traversal",
    dfs:        "DFS Traversal",
    properties: "Graph Properties",
    real:       "Find Route"
};

function showPage(pageName, button) {
    document.querySelectorAll(".page").forEach(function (page) {
        page.classList.remove("active-page");
    });

    $(pageName).classList.add("active-page");
    $("page-title").innerText = pageTitles[pageName];

    document.querySelectorAll(".nav-item").forEach(function (item) {
        item.classList.toggle("active", item.dataset.page === pageName);
    });

    $("mapCard").style.display = pageName === "properties" ? "none" : "block";

    if (map && pageName !== "properties") {
        setTimeout(function () { map.invalidateSize(); }, 50);
    }
    if (pageName === "properties") {
        loadGraphInfo();
    }
}

function fillDropdowns() {
    const names = Object.keys(locations);

    ["source", "destination", "bfs-start", "dfs-start"].forEach(function (id) {
        const select = $(id);
        select.innerHTML = names.map(function (n) {
            return '<option value="' + escapeHtml(n) + '">' + escapeHtml(n) + "</option>";
        }).join("");
    });

    $("destination").selectedIndex = 1;
}

async function checkServer() {
    const badge = $("serverStatus");

    try {
        await callApi("/ping");
        badge.className = "status online";
        badge.innerHTML = '<span class="dot"></span> System Online';
        return true;
    } catch (error) {
        badge.className = "status offline";
        badge.innerHTML = '<span class="dot"></span> Server Offline (start graph.exe)';
        return false;
    }
}

async function findRoute() {
    const source = $("source").value;
    const destination = $("destination").value;
    const result = $("routeResult");

    clearError(result);

    if (source === destination) {
        showError(result, "Invalid Route", "Source and destination cannot be the same.");
        return;
    }

    result.innerHTML = "<h3>Calculating Route...</h3><p>Running Dijkstra's algorithm in C++...</p>";

    try {
        const data = await callApi(
            "/route?from=" + encodeURIComponent(source) +
            "&to=" + encodeURIComponent(destination)
        );

        result.innerHTML =
            "<h3>Shortest Route Found</h3>" +
            pathChips(data.path) +
            "<p><strong>Total Distance:</strong> " + data.distance + " km</p>" +
            "<p><strong>Algorithm:</strong> " + escapeHtml(data.algorithm) + "</p>" +
            "<p><strong>Source:</strong> " + escapeHtml(data.source) + "</p>" +
            "<p><strong>Destination:</strong> " + escapeHtml(data.destination) + "</p>" +
            "<p><strong>Stops (vertices):</strong> " + data.path.length +
            " &nbsp; <strong>Roads used (edges):</strong> " + (data.path.length - 1) + "</p>";

        $("mapCaption").innerText = "Shortest route drawn on real roads: " + data.path.join(" → ");

        const roadInfo = await drawShortestRoute(data.path);

        if (roadInfo) {
            result.innerHTML +=
                "<p><strong>Real Road Distance:</strong> " + roadInfo.distance.toFixed(2) + " km" +
                " &nbsp; <strong>Estimated Time:</strong> " + roadInfo.duration + " min</p>";
        }
    } catch (error) {
        showError(result, "Connection Error",
            error.message + " — make sure graph.exe is running on http://localhost:9090");
    }
}

async function runTraversal(kind) {
    const start = $(kind + "-start").value;
    const result = $(kind + "-result");
    const label = kind.toUpperCase();

    clearError(result);
    result.innerHTML = "<h3>Running " + label + "...</h3><p>Executing in C++...</p>";

    try {
        const data = await callApi("/" + kind + "?start=" + encodeURIComponent(start));

        result.innerHTML =
            "<h3>" + label + " Traversal</h3>" +
            pathChips(data.path) +
            "<p><strong>Algorithm:</strong> " + escapeHtml(data.algorithm) + "</p>" +
            "<p><strong>Data Structure:</strong> " + escapeHtml(data.dataStructure) + "</p>" +
            "<p><strong>Start Vertex:</strong> " + escapeHtml(data.start) + "</p>" +
            "<p><strong>Vertices Visited:</strong> " + data.path.length + "</p>";
    } catch (error) {
        showError(result, "Connection Error", error.message);
    }
}

function runBFS() { runTraversal("bfs"); }
function runDFS() { runTraversal("dfs"); }

async function loadGraphInfo() {
    const result = $("propertiesResult");
    clearError(result);

    try {
        const info = await callApi("/info");

        $("statVertices").innerText = info.vertices;
        $("statEdges").innerText = info.edges;
        $("statDegrees").innerText = info.sumOfDegrees;
        $("statConnected").innerText = info.connected ? "Yes" : "No";

        let degreeRows = info.degrees.map(function (d) {
            return "<tr><td>" + escapeHtml(d.name) + "</td><td>" + d.degree + "</td></tr>";
        }).join("");

        let matrix = "<tr><th></th>" + info.names.map(function (n) {
            return "<th>" + escapeHtml(n) + "</th>";
        }).join("") + "</tr>";

        info.matrix.forEach(function (row, i) {
            matrix += "<tr><th>" + escapeHtml(info.names[i]) + "</th>" +
                row.map(function (value) {
                    return value === 0
                        ? '<td class="zero">0</td>'
                        : '<td class="edge">' + value + "</td>";
                }).join("") + "</tr>";
        });

        let edgeRows = info.roads.map(function (r) {
            return "<tr><td>" + escapeHtml(r.from) + "</td><td>" +
                escapeHtml(r.to) + "</td><td>" + r.weight + " km</td></tr>";
        }).join("");

        result.innerHTML =
            "<h3>Handshaking Lemma</h3>" +
            '<div class="formula">Σ deg(v) = 2|E| &nbsp;→&nbsp; ' +
                info.sumOfDegrees + " = 2 × " + info.edges + "</div>" +
            "<p><strong>Graph:</strong> undirected, weighted, simple. " +
            "<strong>Connected:</strong> " + (info.connected ? "Yes" : "No") + "</p>" +

            "<h3 style='margin-top:16px'>Degree of Each Vertex</h3>" +
            '<div class="table-wrap"><table><thead><tr><th>Vertex</th><th>deg(v)</th></tr></thead><tbody>' +
                degreeRows + "</tbody></table></div>" +

            "<h3 style='margin-top:16px'>Weighted Adjacency Matrix</h3>" +
            '<div class="table-wrap"><table>' + matrix + "</table></div>" +

            "<h3 style='margin-top:16px'>Edge List</h3>" +
            '<div class="table-wrap"><table><thead><tr><th>From</th><th>To</th><th>Weight</th></tr></thead><tbody>' +
                edgeRows + "</tbody></table></div>";
    } catch (error) {
        showError(result, "Connection Error",
            error.message + " — make sure graph.exe is running.");
    }
}

async function geocodeRealLocation(query) {
    const url =
        "https://nominatim.openstreetmap.org/search" +
        "?format=jsonv2&limit=1&countrycodes=in" +
        "&q=" + encodeURIComponent(query);

    const response = await fetch(url);

    if (!response.ok) {
        throw new Error("Geocoding Error: " + response.status);
    }

    const data = await response.json();

    if (!data || data.length === 0) {
        throw new Error("Location not found.");
    }

    const place = data[0];

    return {
        name: place.display_name || query,
        longitude: parseFloat(place.lon),
        latitude: parseFloat(place.lat)
    };
}

function shortName(fullName) {
    return String(fullName).split(",").slice(0, 2).join(",").trim();
}

async function searchRealPlace(role) {
    const input = $("real" + role);
    const result = $("real" + role + "Result");
    const query = input.value.trim();

    clearError(result);

    if (query === "") {
        showError(result, "Enter " + role, "Please enter a " + role.toLowerCase() + " location.");
        return;
    }

    result.innerHTML = "<h3>Searching " + role + "...</h3><p>Finding real coordinates...</p>";

    try {
        const location = await geocodeRealLocation(query);

        if (role === "Source") realSourceLocation = location;
        else                   realDestinationLocation = location;

        if (placeMarkers[role]) {
            map.removeLayer(placeMarkers[role]);
        }

        placeMarkers[role] = L.circleMarker([location.latitude, location.longitude], {
            radius: 9,
            color: "#134e4a",
            fillColor: role === "Source" ? "#115e59" : "#f97316",
            fillOpacity: 1,
            weight: 3
        })
        .bindTooltip(role + ": " + shortName(location.name), { permanent: true, direction: "top", offset: [0, -8] })
        .addTo(map);

        if (realSourceLocation && realDestinationLocation) {
            map.fitBounds([
                [realSourceLocation.latitude, realSourceLocation.longitude],
                [realDestinationLocation.latitude, realDestinationLocation.longitude]
            ], { padding: [70, 70] });
        } else {
            map.setView([location.latitude, location.longitude], 14);
        }

        result.innerHTML =
            "<h3>" + role + " Found</h3>" +
            "<p><strong>Name:</strong> " + escapeHtml(location.name) + "</p>" +
            "<p><strong>Latitude:</strong> " + location.latitude.toFixed(6) + "</p>" +
            "<p><strong>Longitude:</strong> " + location.longitude.toFixed(6) + "</p>";
    } catch (error) {
        console.error(error);

        if (role === "Source") realSourceLocation = null;
        else                   realDestinationLocation = null;

        showError(result, "Search Error", error.message);
    }
}

function searchRealSource()      { searchRealPlace("Source"); }
function searchRealDestination() { searchRealPlace("Destination"); }

async function findRealRoadRoute() {
    const result = $("realRouteResult");
    clearError(result);

    if (!realSourceLocation) {
        showError(result, "Source Missing", "Search the source location first.");
        return;
    }
    if (!realDestinationLocation) {
        showError(result, "Destination Missing", "Search the destination location first.");
        return;
    }

    result.innerHTML = "<h3>Finding Shortest Route...</h3><p>Comparing road routes...</p>";

    const start = realSourceLocation;
    const end = realDestinationLocation;

    const url =
        "https://router.project-osrm.org/route/v1/driving/" +
        start.longitude + "," + start.latitude + ";" +
        end.longitude + "," + end.latitude +
        "?overview=full&geometries=geojson&alternatives=true";

    try {
        const response = await fetch(url);

        if (!response.ok) {
            throw new Error("Routing Error: " + response.status);
        }

        const data = await response.json();

        if (data.code !== "Ok" || !data.routes || data.routes.length === 0) {
            throw new Error("No road route found between these places.");
        }

        const routes = data.routes.slice().sort(function (a, b) {
            return a.distance - b.distance;
        });
        const best = routes[0];

        clearRoute();

        routes.slice(1).forEach(function (route) {
            L.polyline(route.geometry.coordinates.map(function (c) { return [c[1], c[0]]; }), {
                color: "#94a3b8",
                weight: 5,
                opacity: 0.8
            }).addTo(routeLayer);
        });

        const bestLine = L.polyline(best.geometry.coordinates.map(function (c) { return [c[1], c[0]]; }), {
            color: "#f97316",
            weight: 8,
            opacity: 0.95
        }).addTo(routeLayer);

        map.fitBounds(bestLine.getBounds(), { padding: [60, 60] });

        $("mapCaption").innerText = "Shortest route: " + shortName(start.name) + " → " + shortName(end.name);

        let others = "";
        routes.slice(1).forEach(function (route, index) {
            others += "<p>Alternative " + (index + 1) + ": " + (route.distance / 1000).toFixed(2) +
                " km, " + Math.round(route.duration / 60) + " min</p>";
        });

        result.innerHTML =
            "<h3>Shortest Route Found</h3>" +
            "<p><strong>From:</strong> " + escapeHtml(start.name) + "</p>" +
            "<p><strong>To:</strong> " + escapeHtml(end.name) + "</p>" +
            "<p><strong>Shortest Distance:</strong> " + (best.distance / 1000).toFixed(2) + " km</p>" +
            "<p><strong>Estimated Time:</strong> " + Math.round(best.duration / 60) + " minutes</p>" +
            "<p><strong>Routes compared:</strong> " + routes.length + "</p>" + others;
    } catch (error) {
        console.error(error);
        showError(result, "Route Error", error.message);
    }
}

async function updateRoadWeight(from, to, weight) {
    return callApi(
        "/update-road?from=" + encodeURIComponent(from) +
        "&to=" + encodeURIComponent(to) +
        "&weight=" + encodeURIComponent(weight)
    );
}

window.onload = async function () {
    initializeMap();
    fillDropdowns();

    if (await checkServer()) {
        loadGraphInfo();
    }

    setInterval(checkServer, 10000);
};