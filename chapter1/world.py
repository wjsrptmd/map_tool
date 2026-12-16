"""Chapter one field layouts in (x,y) order."""
HOME, FOREST, WIND = (2, 1), (3, 1), (4, 1)
names = {
    HOME: ('흰여우 마을', 'White Fox Village'),
    FOREST: ('뒷산 · 소나무 숲', 'Pine Woods'),
    WIND: ('뒷산 · 별이 떨어진 능선', 'Starfall Ridge'),
}


def layout(place):
    paths, water, props = set(), set(), []

    def box(tiles, x, y, w, h):
        tiles.update((a, b) for a in range(x, x + w) for b in range(y, y + h))

    def put(kind, *points):
        for x, y in points:
            props.append(dict(instanceId=f"sample_{place[0]}_{place[1]}_{len(props)}",
                              objectId=f"{kind:08}", position=dict(x=x, y=y)))

    if place == HOME:
        box(water, 16, 0, 3, 24)
        box(paths, 7, 11, 24, 2)
        box(paths, 9, 7, 2, 13)
        box(paths, 25, 6, 2, 14)
        box(paths, 20, 16, 16, 2)
        box(paths, 12, 2, 2, 10)
        put(9, (24, 7), (6, 16))
        put(8, (6, 7), (29, 12), (23, 18))
        put(7, (10, 3), (20, 5), (11, 18), (32, 7))
        put(4, (3, 7), (5, 4), (12, 14), (2, 14), (30, 7), (21, 10),
            (33, 11), (28, 19), (13, 4), (20, 19), (28, 4), (34, 17))
        put(2, (14, 9), (20, 13), (15, 16), (4, 11), (21, 7))
        put(1, (5, 12), (13, 13), (14, 7), (23, 9), (22, 14), (8, 15))
    elif place == FOREST:
        box(paths, 3, 14, 16, 2)
        box(paths, 17, 10, 2, 6)
        box(paths, 17, 10, 16, 2)
        box(water, 10, 7, 6, 4)
        box(water, 9, 8, 8, 2)
        put(6, (14, 1), (21, 12), (4, 6), (31, 2))
        for y in (1, 4, 7, 12, 17, 20):
            for x in range(2, 37, 3):
                if (x < 5 or x > 8 or y > 12) and (y > 16 or y < 5 or x > 20) and not (20 <= x <= 26 and 12 <= y <= 17):
                    put(4, (x, y))
        put(2, (11, 13), (14, 12), (20, 9), (28, 9), (30, 12))
        put(1, (14, 16), (12, 12), (21, 8), (25, 9), (16, 13))
    elif place == WIND:
        box(paths, 4, 12, 31, 2)
        box(paths, 21, 4, 2, 16)
        box(paths, 21, 4, 11, 2)
        box(water, 27, 16, 13, 8)
        box(water, 32, 15, 8, 2)
        put(7, (16, 9), (16, 15), (24, 7))
        put(4, (4, 8), (7, 7), (12, 9), (10, 15), (12, 16), (1, 10),
            (18, 5), (28, 9), (31, 8), (18, 17), (25, 17), (24, 2))
        put(2, (26, 11), (25, 14), (13, 14), (14, 15), (23, 8), (19, 8), (29, 7))
        put(1, (9, 14), (10, 11), (14, 11), (20, 14), (29, 11))
    else:
        raise ValueError(place)
    water.difference_update(paths)

    def tile(x, y):
        for cells, base in ((paths, 62), (water, 78)):
            if (x, y) in cells:
                mask = sum(bit for bit, dx, dy in [(1, 0, -1), (2, 1, 0), (4, 0, 1), (8, -1, 0)]
                           if (x + dx, y + dy) in cells)
                return base + mask
        return 59 + (2 * x + y + (x * y) % 7) % 3

    rows = ["kind-world", "name-" + names[place][0], "width-40", "height-24", "-"]
    rows.extend("-".join(f"{tile(x, y):08}" for x in range(40)) for y in range(24))
    return "\n".join(rows) + "\n", dict(map=dict(x=place[0], y=place[1]), objects=props)
