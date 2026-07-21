import heapq

# Directions: Up, Down, Left, Right
DIRS = [(-1, 0, 'U'), (1, 0, 'D'), (0, -1, 'L'), (0, 1, 'R')]

def manhattan(x1, y1, x2, y2):
    return abs(x1 - x2) + abs(y1 - y2)

def a_star(n, m, start, goal, maze):
    sx, sy = start
    gx, gy = goal

    pq = []
    heapq.heappush(pq, (manhattan(sx, sy, gx, gy), 0, sx, sy, ""))
    visited = set()

    while pq:
        f, g, x, y, path = heapq.heappop(pq)

        if (x, y) in visited:
            continue
        visited.add((x, y))

        if (x, y) == (gx, gy):
            return g, path

        for dx, dy, move in DIRS:
            nx, ny = x + dx, y + dy

            if 0 <= nx < n and 0 <= ny < m:
                if maze[nx][ny] == '0' and (nx, ny) not in visited:
                    new_g = g + 1
                    new_h = manhattan(nx, ny, gx, gy)
                    new_f = new_g + new_h
                    heapq.heappush(pq, (new_f, new_g, nx, ny, path + move))

    return -1, ""

# ---------------- INPUT ----------------
n, m = map(int, input().split())
a, b = map(int, input().split())   # start
c, d = map(int, input().split())   # goal

maze = []
for _ in range(n):
    maze.append(input().strip())

# ---------------- RUN ----------------
cost, path = a_star(n, m, (a, b), (c, d), maze)

# ---------------- OUTPUT ----------------
if cost == -1:
    print(-1)
else:
    print(cost)
    print(path)