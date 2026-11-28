#include <iostream>
#include <vector>
#include <queue>
#include <string>
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <winsock2.h>
#include <windows.h>

using namespace std;

const int N = 6;
const int SERVER_PORT = 9090;

string locations[N] = {
    "Bhugaon",
    "Kothrud",
    "Swargate",
    "VIT College",
    "Katraj",
    "Shivajinagar"
};

struct Edge
{
    int to;
    int weight;
};

vector<Edge> graph[N];
CRITICAL_SECTION graphLock;

void addEdge(int u, int v, int weight)
{
    Edge a = { v, weight };
    Edge b = { u, weight };
    graph[u].push_back(a);
    graph[v].push_back(b);
}

bool edgeLess(const Edge &a, const Edge &b)
{
    return a.to < b.to;
}

void createGraph()
{

    addEdge(0, 1, 6);
    addEdge(1, 2, 8);
    addEdge(1, 5, 9);
    addEdge(2, 3, 5);
    addEdge(2, 4, 6);
    addEdge(0, 4, 16);
   addEdge(2, 5, 5);

    for (int i = 0; i < N; i++)
        sort(graph[i].begin(), graph[i].end(), edgeLess);
}

string toLower(string s)
{
    for (size_t i = 0; i < s.length(); i++)
        s[i] = (char)tolower((unsigned char)s[i]);
    return s;
}

string trim(string s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

int getNode(string name)
{
    name = toLower(trim(name));

    for (int i = 0; i < N; i++)
    {
        if (name == toLower(locations[i]))
            return i;
    }
    return -1;
}

string pathToString(const vector<int> &path, const string &sep)
{
    string out;
    for (size_t i = 0; i < path.size(); i++)
    {
        out += locations[path[i]];
        if (i != path.size() - 1)
            out += sep;
    }
    return out;
}

string jsonList(const vector<int> &items)
{
    string json = "[";
    for (size_t i = 0; i < items.size(); i++)
    {
        json += "\"" + locations[items[i]] + "\"";
        if (i != items.size() - 1)
            json += ",";
    }
    json += "]";
    return json;
}

struct PathResult
{
    bool found;
    int distance;
    vector<int> path;
};

PathResult runDijkstra(int source, int destination)
{
    PathResult result;
    result.found = false;
    result.distance = -1;

    vector<int> dist(N, INT_MAX);
    vector<int> parent(N, -1);

    priority_queue< pair<int, int>,
                    vector< pair<int, int> >,
                    greater< pair<int, int> > > pq;

    dist[source] = 0;
    pq.push(make_pair(0, source));

    EnterCriticalSection(&graphLock);

    while (!pq.empty())
    {
        int d = pq.top().first;
        int u = pq.top().second;
        pq.pop();

        if (d > dist[u])
            continue;

        for (size_t i = 0; i < graph[u].size(); i++)
        {
            int v = graph[u][i].to;
            int w = graph[u][i].weight;

            if (dist[u] + w < dist[v])
            {
                dist[v] = dist[u] + w;
                parent[v] = u;
                pq.push(make_pair(dist[v], v));
            }
        }
    }

    LeaveCriticalSection(&graphLock);

    if (dist[destination] == INT_MAX)
        return result;

    int current = destination;
    while (current != -1)
    {
        result.path.push_back(current);
        current = parent[current];
    }
    reverse(result.path.begin(), result.path.end());

    result.found = true;
    result.distance = dist[destination];
    return result;
}

vector<int> bfs(int source)
{
    vector<int> visited(N, 0);
    vector<int> order;
    queue<int> q;

    EnterCriticalSection(&graphLock);

    visited[source] = 1;
    q.push(source);

    while (!q.empty())
    {
        int u = q.front();
        q.pop();
        order.push_back(u);

        for (size_t i = 0; i < graph[u].size(); i++)
        {
            int v = graph[u][i].to;
            if (!visited[v])
            {
                visited[v] = 1;
                q.push(v);
            }
        }
    }

    LeaveCriticalSection(&graphLock);
    return order;
}

vector<int> dfs(int source)
{
    vector<int> visited(N, 0);
    vector<int> order;
    vector<int> st;

    EnterCriticalSection(&graphLock);

    st.push_back(source);

    while (!st.empty())
    {
        int u = st.back();
        st.pop_back();

        if (visited[u])
            continue;

        visited[u] = 1;
        order.push_back(u);

        for (int i = (int)graph[u].size() - 1; i >= 0; i--)
        {
            int v = graph[u][i].to;
            if (!visited[v])
                st.push_back(v);
        }
    }

    LeaveCriticalSection(&graphLock);
    return order;
}

int degreeOf(int v)
{
    return (int)graph[v].size();
}

int edgeCount()
{
    int total = 0;
    for (int i = 0; i < N; i++)
        total += degreeOf(i);
    return total / 2;
}

bool isConnected()
{
    vector<int> order = bfs(0);
    return (int)order.size() == N;
}

bool updateRoadWeight(int u, int v, int weight)
{
    bool changed = false;

    EnterCriticalSection(&graphLock);

    for (size_t i = 0; i < graph[u].size(); i++)
        if (graph[u][i].to == v) { graph[u][i].weight = weight; changed = true; }

    for (size_t i = 0; i < graph[v].size(); i++)
        if (graph[v][i].to == u) { graph[v][i].weight = weight; }

    LeaveCriticalSection(&graphLock);
    return changed;
}

string buildInfoJson()
{
    EnterCriticalSection(&graphLock);

    int matrix[N][N];
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            matrix[i][j] = 0;

    for (int u = 0; u < N; u++)
        for (size_t k = 0; k < graph[u].size(); k++)
            matrix[u][graph[u][k].to] = graph[u][k].weight;

    string json = "{\"success\":true";

    json += ",\"vertices\":" + to_string(N);
    json += ",\"edges\":" + to_string(edgeCount());

    int sumDegree = 0;
    json += ",\"degrees\":[";
    for (int i = 0; i < N; i++)
    {
        sumDegree += degreeOf(i);
        json += "{\"name\":\"" + locations[i] + "\",\"degree\":" +
                to_string(degreeOf(i)) + "}";
        if (i != N - 1) json += ",";
    }
    json += "]";

    json += ",\"sumOfDegrees\":" + to_string(sumDegree);

    json += ",\"roads\":[";
    bool first = true;
    for (int u = 0; u < N; u++)
        for (size_t k = 0; k < graph[u].size(); k++)
            if (u < graph[u][k].to)
            {
                if (!first) json += ",";
                first = false;
                json += "{\"from\":\"" + locations[u] + "\",\"to\":\"" +
                        locations[graph[u][k].to] + "\",\"weight\":" +
                        to_string(graph[u][k].weight) + "}";
            }
    json += "]";

    json += ",\"names\":[";
    for (int i = 0; i < N; i++)
    {
        json += "\"" + locations[i] + "\"";
        if (i != N - 1) json += ",";
    }
    json += "]";

    json += ",\"matrix\":[";
    for (int i = 0; i < N; i++)
    {
        json += "[";
        for (int j = 0; j < N; j++)
        {
            json += to_string(matrix[i][j]);
            if (j != N - 1) json += ",";
        }
        json += "]";
        if (i != N - 1) json += ",";
    }
    json += "]";

    LeaveCriticalSection(&graphLock);

    json += string(",\"connected\":") + (isConnected() ? "true" : "false");
    json += "}";
    return json;
}

string urlDecode(const string &s)
{
    string result;

    for (size_t i = 0; i < s.length(); i++)
    {
        if (s[i] == '+')
        {
            result += ' ';
        }
        else if (s[i] == '%' && i + 2 < s.length())
        {
            string hex = s.substr(i + 1, 2);
            result += (char)strtol(hex.c_str(), NULL, 16);
            i += 2;
        }
        else
        {
            result += s[i];
        }
    }
    return result;
}

string getParameter(const string &path, const string &key)
{
    size_t q = path.find('?');
    if (q == string::npos) return "";

    string query = path.substr(q + 1);
    size_t pos = 0;

    while (pos < query.length())
    {
        size_t amp = query.find('&', pos);
        string pair = (amp == string::npos) ? query.substr(pos)
                                            : query.substr(pos, amp - pos);

        size_t eq = pair.find('=');
        if (eq != string::npos && pair.substr(0, eq) == key)
            return urlDecode(pair.substr(eq + 1));

        if (amp == string::npos) break;
        pos = amp + 1;
    }
    return "";
}

void sendResponse(SOCKET client, const string &body)
{
    string header =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "Connection: close\r\n"
        "Content-Length: " + to_string(body.length()) + "\r\n\r\n";

    string response = header + body;
    size_t total = 0;

    while (total < response.length())
    {
        int sent = send(client, response.c_str() + total,
                        (int)(response.length() - total), 0);
        if (sent <= 0) break;
        total += sent;
    }
}

string errorJson(const string &message)
{
    return "{\"success\":false,\"message\":\"" + message + "\"}";
}

string handleRoute(const string &path)
{
    int s = getNode(getParameter(path, "from"));
    int d = getNode(getParameter(path, "to"));

    if (s == -1 || d == -1)
        return errorJson("Invalid location name");

    PathResult r = runDijkstra(s, d);

    if (!r.found)
        return errorJson("No path found");

    cout << "\n[API] Dijkstra: " << locations[s] << " -> " << locations[d]
         << "  (" << r.distance << " km)" << endl;

    return "{\"success\":true,"
           "\"algorithm\":\"Dijkstra's Algorithm\","
           "\"source\":\"" + locations[s] + "\","
           "\"destination\":\"" + locations[d] + "\","
           "\"distance\":" + to_string(r.distance) + ","
           "\"path\":" + jsonList(r.path) + "}";
}

string handleBfs(const string &path)
{
    int s = getNode(getParameter(path, "start"));
    if (s == -1) return errorJson("Invalid start location");

    vector<int> order = bfs(s);
    cout << "\n[API] BFS from " << locations[s] << endl;

    return "{\"success\":true,"
           "\"algorithm\":\"Breadth First Search\","
           "\"dataStructure\":\"Queue (FIFO)\","
           "\"start\":\"" + locations[s] + "\","
           "\"path\":" + jsonList(order) + "}";
}

string handleDfs(const string &path)
{
    int s = getNode(getParameter(path, "start"));
    if (s == -1) return errorJson("Invalid start location");

    vector<int> order = dfs(s);
    cout << "\n[API] DFS from " << locations[s] << endl;

    return "{\"success\":true,"
           "\"algorithm\":\"Depth First Search\","
           "\"dataStructure\":\"Stack (LIFO)\","
           "\"start\":\"" + locations[s] + "\","
           "\"path\":" + jsonList(order) + "}";
}

string handleUpdate(const string &path)
{
    int u = getNode(getParameter(path, "from"));
    int v = getNode(getParameter(path, "to"));
    int w = atoi(getParameter(path, "weight").c_str());

    if (u == -1 || v == -1)  return errorJson("Invalid location name");
    if (w <= 0)              return errorJson("Weight must be positive");

    if (!updateRoadWeight(u, v, w))
        return errorJson("Road does not exist between these locations");

    cout << "\n[API] Road updated: " << locations[u] << " <-> "
         << locations[v] << " = " << w << " km" << endl;

    return "{\"success\":true,\"message\":\"Road weight updated\"}";
}

string routeRequest(const string &path)
{
    if (path.find("/graph/route") == 0)        return handleRoute(path);
    if (path.find("/graph/bfs") == 0)          return handleBfs(path);
    if (path.find("/graph/dfs") == 0)          return handleDfs(path);
    if (path.find("/graph/info") == 0)         return buildInfoJson();
    if (path.find("/graph/update-road") == 0)  return handleUpdate(path);

    return "{\"success\":true,"
           "\"message\":\"Smart City Route Finder API is running\","
           "\"course\":\"CSM001\"}";
}

DWORD WINAPI serverThread(LPVOID)
{
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cout << "Winsock initialization failed!\n";
        return 1;
    }

    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == INVALID_SOCKET)
    {
        cout << "Socket creation failed!\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in server;
    server.sin_family = AF_INET;
    server.sin_port = htons(SERVER_PORT);
    server.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (sockaddr *)&server, sizeof(server)) == SOCKET_ERROR)
    {
        cout << "Port " << SERVER_PORT << " is already in use!\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    listen(serverSocket, 5);
    cout << "\nAPI SERVER STARTED: http://localhost:" << SERVER_PORT << endl;

    while (true)
    {
        SOCKET client = accept(serverSocket, NULL, NULL);
        if (client == INVALID_SOCKET)
            continue;

        char buffer[4096] = { 0 };
        int bytes = recv(client, buffer, sizeof(buffer) - 1, 0);

        if (bytes > 0)
        {
            string request(buffer);

            if (request.find("OPTIONS ") == 0)
            {
                sendResponse(client, "{}");
            }
            else if (request.find("GET ") == 0)
            {
                size_t start = 4;
                size_t end = request.find(" ", start);
                string path = request.substr(start, end - start);

                sendResponse(client, routeRequest(path));
            }
        }

        closesocket(client);
    }

    closesocket(serverSocket);
    WSACleanup();
    return 0;
}

void printLocations()
{
    cout << "\nAvailable Locations:\n";
    for (int i = 0; i < N; i++)
        cout << "  " << i << ". " << locations[i] << " (degree "
             << degreeOf(i) << ")\n";
}

void consoleDijkstra()
{
    int s, d;
    printLocations();

    cout << "\nEnter Source Node (0-" << N - 1 << "): ";
    if (!(cin >> s)) return;
    cout << "Enter Destination Node (0-" << N - 1 << "): ";
    if (!(cin >> d)) return;

    if (s < 0 || s >= N || d < 0 || d >= N)
    {
        cout << "\nInvalid location number!\n";
        return;
    }

    PathResult r = runDijkstra(s, d);

    cout << "\n========== DIJKSTRA OUTPUT ==========\n";
    if (!r.found)
    {
        cout << "No path found!\n";
    }
    else
    {
        cout << "Source      : " << locations[s] << endl;
        cout << "Destination : " << locations[d] << endl;
        cout << "Shortest Path: " << pathToString(r.path, " -> ") << endl;
        cout << "Total Distance: " << r.distance << " km\n";
    }
    cout << "=====================================\n";
}

void consoleTraversal(bool useBfs)
{
    int s;
    printLocations();

    cout << "\nEnter Start Node (0-" << N - 1 << "): ";
    if (!(cin >> s)) return;

    if (s < 0 || s >= N)
    {
        cout << "\nInvalid location number!\n";
        return;
    }

    vector<int> order = useBfs ? bfs(s) : dfs(s);

    cout << "\n" << (useBfs ? "BFS" : "DFS") << " Traversal: "
         << pathToString(order, " -> ") << endl;
}

void consoleInfo()
{
    cout << "\n========== GRAPH PROPERTIES ==========\n";
    cout << "Vertices |V|  : " << N << endl;
    cout << "Edges    |E|  : " << edgeCount() << endl;

    int sum = 0;
    for (int i = 0; i < N; i++)
    {
        cout << "deg(" << locations[i] << ") = " << degreeOf(i) << endl;
        sum += degreeOf(i);
    }

    cout << "Sum of degrees : " << sum << " = 2 x " << edgeCount()
         << " (Handshaking Lemma)\n";
    cout << "Connected      : " << (isConnected() ? "Yes" : "No") << endl;
    cout << "======================================\n";
}

void consoleMode()
{
    int choice;

    while (true)
    {
        cout << "\n========================================\n";
        cout << "       SMART CITY ROUTE FINDER          \n";
        cout << "   CSM001: Discrete Structure & Graph   \n";
        cout << "========================================\n";
        cout << "1. Shortest Route (Dijkstra)\n";
        cout << "2. BFS Traversal\n";
        cout << "3. DFS Traversal\n";
        cout << "4. Graph Properties\n";
        cout << "0. Exit\n";
        cout << "Enter Choice: ";

        if (!(cin >> choice))
            break;

        if (choice == 0)
            break;
        else if (choice == 1) consoleDijkstra();
        else if (choice == 2) consoleTraversal(true);
        else if (choice == 3) consoleTraversal(false);
        else if (choice == 4) consoleInfo();
        else cout << "\nInvalid choice!\n";
    }
}

int main()
{
    InitializeCriticalSection(&graphLock);
    createGraph();

    cout << "Starting Smart City Route Finder...\n";

    HANDLE server = CreateThread(NULL, 0, serverThread, NULL, 0, NULL);

    if (server == NULL)
    {
        cout << "Could not start API server!\n";
        return 1;
    }

    consoleMode();

    cout << "\nConsole Mode Closed.\n";
    cout << "API server will stop when this program exits.\n";

    TerminateThread(server, 0);
    CloseHandle(server);
    DeleteCriticalSection(&graphLock);

    return 0;
}