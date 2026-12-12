document.addEventListener('DOMContentLoaded', () => {
    const chartDataElement = document.getElementById('dongle-platforms-data');
    const data = JSON.parse(chartDataElement.textContent);

    // Stack the platform lines: The top line is the number of all active dongles.
    const scales = data.options.scales;
    scales.y = Object.assign({}, scales.y, { stacked: true });

    // One tooltip for all platforms of a day.
    data.options.interaction = { mode: 'index', intersect: false };

    new Chart(document.getElementById('dongle-platforms').getContext('2d'), data);
});
