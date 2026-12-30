"""Draw the three trajectories using the recorded cognitive complexity peaks."""
from verify import GROUPS, PROJECTS, ROOT, read_csv


def chart():
    records = read_csv('snapshots.csv')
    scores = {(r['project'], r['group'], int(r['stage'])): int(r['cog']) for r in records}
    colors = ['#9b4609', '#006d72']
    labels = ['双仓订单', '智能快递柜', '库存管理']
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1080 380" role="img">',
             '<title>单函数认知复杂度峰值，R0 至 R5</title>',
             '<rect width="1080" height="380" rx="14" fill="#f7f9fc"/>',
             '<g font-family="system-ui, sans-serif" fill="#1b3047">']

    def text(x, y, value, size=16, color='#1b3047', weight=400, anchor='middle'):
        parts.append(f'<text x="{x}" y="{y}" text-anchor="{anchor}" fill="{color}" '
                     f'font-size="{size}" font-weight="{weight}">{value}</text>')

    def line(x, y, right, end, color='#d6dfe8', width=1, dash='none'):
        parts.append(f'<line x1="{x}" y1="{y}" x2="{right}" y2="{end}" '
                     f'stroke="{color}" stroke-width="{width}" stroke-dasharray="{dash}"/>')

    def marker(x, y, group):
        if group == 0:
            parts.append(f'<rect x="{x-4}" y="{y-4}" width="8" height="8" fill="{colors[0]}"/>')
        else:
            parts.append(f'<circle cx="{x}" cy="{y}" r="4.5" fill="{colors[1]}"/>')

    text(27, 38, '单函数认知复杂度峰值', 23, weight=700, anchor='start')
    for k, x in enumerate((735, 912)):
        line(x, 31, x+40, 31, colors[k], 3, '7 4' if k == 0 else 'none')
        marker(x+20, 31, k)
        text(x+50, 37, GROUPS[k], 17, colors[k], 600, 'start')
    line(25, 60, 1055, 60)
    for panel, project in enumerate(PROJECTS):
        start = 55 + 353 * panel
        text(start+121, 96, labels[panel], 20, weight=650)
        for tick in range(0, 51, 10):
            y = 323 - tick*4
            line(start, y, start+245, y)
            text(start-12, y+5, tick, 15, '#53677d', anchor='end')
        for stage in range(6):
            text(start+stage*49, 351, f'R{stage}', 15, '#53677d')
        for k, group in enumerate(GROUPS):
            points = [(start+49*i, 323-4*scores[project, group, i]) for i in range(6)]
            for (x1, y1), (x2, y2) in zip(points, points[1:]):
                line(x1, y1, x2, y2, colors[k], 3, '7 4' if k == 0 else 'none')
            for point in points:
                marker(*point, k)
            text(start+256, points[-1][1]+(3 if k == 0 else 9),
                 scores[project, group, 5], 18, colors[k], 700, 'start')
    parts.append('</g></svg>')
    return '\n'.join(parts) + '\n'


if __name__ == '__main__':
    (ROOT / 'complexity.svg').write_text(chart(), encoding='utf-8', newline='\n')
