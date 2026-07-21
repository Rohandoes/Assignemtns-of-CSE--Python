from collections import deque

def bfs(n, adj, goal):
    dist = [-1] * (n + 1)
    queue = deque([goal])
    dist[goal] = 0

    while queue:
        node = queue.popleft()
        for nei in adj[node]:
            if dist[nei] == -1:
                dist[nei] = dist[node] + 1
                queue.append(nei)

    return dist

# ---------------- INPUT ----------------
n, m = map(int, input().split())
start, goal = map(int, input().split())

h = {}
for _ in range(n):
    node, val = map(int, input().split())
    h[node] = val

adj = [[] for _ in range(n + 1)]

for _ in range(m):
    u, v = map(int, input().split())
    adj[u].append(v)
    adj[v].append(u)

# ---------------- PROCESS ----------------
dist = bfs(n, adj, goal)

inadmissible = []

for node in range(1, n + 1):
    if h[node] > dist[node]:
        inadmissible.append(node)

# ---------------- OUTPUT ----------------
if not inadmissible:
    print(1)
    print("The heuristic values are admissible.")
else:
    print(0)
    print("Inadmissible nodes:", *inadmissible)