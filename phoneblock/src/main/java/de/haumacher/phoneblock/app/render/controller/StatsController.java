/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.render.controller;

import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

import org.thymeleaf.context.WebContext;

import de.haumacher.phoneblock.app.render.DefaultController;
import de.haumacher.phoneblock.db.DB.DonglePlatformSeries;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.DailyCount;
import de.haumacher.phoneblock.util.I18N;
import jakarta.servlet.http.HttpServletRequest;

public class StatsController extends DefaultController {

	/**
	 * Clients shown in the installation statistics: raw User-Agent product token -> display label.
	 * Agents not in the map are not shown.
	 */
	static final Map<String, String> KNOWN_AGENTS = Map.ofEntries(
		Map.entry("SpamBlocker", "SpamBlocker"),
		Map.entry("FRITZOS_CardDAV_Client", "Fritz!Box"),
		Map.entry("PhoneBlockMobile", "PhoneBlock Mobile"),
		Map.entry("PhoneBlock-Dongle", "PhoneBlock Dongle"),
		Map.entry("PhoneSpamBlocker", "PhoneSpamBlocker"),
		Map.entry("kallm", "Kallm"),
		Map.entry("Rufnummernsperre", "Rufnummernsperre"),
		Map.entry("AntiScam", "Anti Scam"),
		Map.entry("Telqivo", "Telqivo"),
		Map.entry("MySciFiPhoneApp", "MySci_Fi_Phone_App"),
		Map.entry("Phony", "Phony"),
		Map.entry("SmartCallShield", "Smart Call Shield"),
		Map.entry("SpamIdent", "Spam-Ident"),
		Map.entry("CallGate", "CallGate"));

	/**
	 * Number of clients visible by default in the installation statistics. The smaller ones can be
	 * turned on in the legend.
	 */
	static final int VISIBLE_AGENTS = 5;

	/**
	 * Template path for the stats page.
	 */
	public static final String STATS_PAGE = "/stats";

	/**
	 * Days shown in the charts of active uses.
	 */
	static final int ACTIVE_USES_DAYS = 90;

	private static final String[] DIAL_COLORS = {
		"rgb(255, 99, 132)",
		"rgb(54, 162, 235)",
		"rgb(255, 206, 86)",
		"rgb(153, 102, 255)",
		"rgb(255, 159, 64)",
		"rgb(75, 220, 100)",
		"rgb(201, 100, 80)",
		"rgb(100, 149, 237)",
		"rgb(220, 100, 200)",
		"rgb(180, 180, 80)",
		"rgb(128, 128, 128)",
		"rgb(170, 0, 90)",
		"rgb(0, 100, 50)",
		"rgb(110, 70, 30)",
	};

	@Override
	protected void fillContext(WebContext ctx, HttpServletRequest request) {
		super.fillContext(ctx, request);

		Object[] history = DBService.getInstance().getUserRegistrationHistory(30);

		@SuppressWarnings("unchecked")
		List<String> labels = (List<String>) history[0];
		@SuppressWarnings("unchecked")
		List<Integer> data = (List<Integer>) history[1];
		@SuppressWarnings("unchecked")
		LinkedHashMap<String, List<Integer>> perDialData = (LinkedHashMap<String, List<Integer>>) history[2];

		StringBuilder registrationLabels = new StringBuilder();
		registrationLabels.append('[');
		boolean first = true;
		for (String label : labels) {
			if (first) {
				first = false;
			} else {
				registrationLabels.append(',');
			}
			jsString(registrationLabels, label);
		}
		registrationLabels.append(']');

		String userCountLabel = I18N.getMessage(request, "page.stats.userCount");
		String otherLabel = I18N.getMessage(request, "page.stats.otherCountries");

		StringBuilder datasets = new StringBuilder();
		datasets.append('[');

		// Total dataset (teal, thicker line).
		datasets.append("{\"label\":");
		jsString(datasets, userCountLabel);
		datasets.append(",\"data\":");
		appendIntList(datasets, data);
		datasets.append(",\"fill\":false,\"borderColor\":\"rgb(75, 192, 192)\",\"borderWidth\":3,\"tension\":0.1}");

		// Per-dial datasets.
		int colorIndex = 0;
		for (Map.Entry<String, List<Integer>> entry : perDialData.entrySet()) {
			datasets.append(',');
			String key = entry.getKey();
			String dialLabel = "OTHER".equals(key) ? otherLabel : key.isEmpty() ? "?" : key;
			String color = DIAL_COLORS[colorIndex % DIAL_COLORS.length];

			datasets.append("{\"label\":");
			jsString(datasets, dialLabel);
			datasets.append(",\"data\":");
			appendIntList(datasets, entry.getValue());
			datasets.append(",\"fill\":false,\"hidden\":true,\"borderColor\":\"").append(color).append("\",\"tension\":0.1}");

			colorIndex++;
		}

		datasets.append(']');

		int currentUserCount = DBService.getInstance().getUsers();
		int lastClosedDayCount = data.isEmpty() ? 0 : data.get(data.size() - 1);
		request.setAttribute("registrationLabels", registrationLabels.toString());
		request.setAttribute("registrationDatasets", datasets.toString());
		request.setAttribute("currentUserCount", currentUserCount);
		request.setAttribute("todayGrowth", currentUserCount - lastClosedDayCount);

		// Active installations chart.
		long now = System.currentTimeMillis();
		Object[] installations = DBService.getInstance().getActiveInstallationsHistory(ACTIVE_USES_DAYS, now,
			KNOWN_AGENTS.keySet());

		@SuppressWarnings("unchecked")
		List<String> instLabels = (List<String>) installations[0];
		@SuppressWarnings("unchecked")
		LinkedHashMap<String, List<Integer>> perAgentData = (LinkedHashMap<String, List<Integer>>) installations[1];
		@SuppressWarnings("unchecked")
		List<Integer> answerbotData = (List<Integer>) installations[2];

		StringBuilder installationLabels = new StringBuilder();
		installationLabels.append('[');
		first = true;
		for (String label : instLabels) {
			if (first) {
				first = false;
			} else {
				installationLabels.append(',');
			}
			jsString(installationLabels, label);
		}
		installationLabels.append(']');

		String answerbotLabel = I18N.getMessage(request, "page.stats.answerbots");

		request.setAttribute("installationLabels", installationLabels.toString());
		request.setAttribute("installationDatasets",
			installationDatasets(perAgentData, answerbotData, answerbotLabel));

		// Active dongles by platform: stacked, filled lines over the same days.
		List<DonglePlatformSeries> dongles = DBService.getInstance().getActiveDonglesByPlatform(ACTIVE_USES_DAYS, now);
		StringBuilder dongleDatasets = new StringBuilder("[");
		colorIndex = 0;
		for (DonglePlatformSeries platform : dongles) {
			if (dongleDatasets.length() > 1) {
				dongleDatasets.append(',');
			}
			String label = switch (platform.platform()) {
				case OTHER -> otherLabel;
				case UNKNOWN -> I18N.getMessage(request, "page.stats.dongleUnknown");
				default -> platform.platform().tag();
			};
			String color = DIAL_COLORS[colorIndex % DIAL_COLORS.length];
			dongleDatasets.append("{\"label\":");
			jsString(dongleDatasets, label);
			dongleDatasets.append(",\"data\":");
			appendIntList(dongleDatasets, platform.counts());
			dongleDatasets.append(",\"fill\":").append(colorIndex == 0 ? "\"origin\"" : "\"-1\"");
			dongleDatasets.append(",\"borderColor\":\"").append(color).append('"');
			dongleDatasets.append(",\"backgroundColor\":\"").append(transparent(color)).append('"');
			dongleDatasets.append(",\"pointRadius\":0,\"tension\":0.1}");
			colorIndex++;
		}
		dongleDatasets.append(']');
		request.setAttribute("dongleLabels", installationLabels.toString());
		request.setAttribute("dongleDatasets", dongleDatasets.toString());

		// Blocked numbers by country pie chart.
		List<DailyCount> countryCounts = DBService.getInstance().getBlockedNumbersByCountry();

		StringBuilder pieLabels = new StringBuilder();
		StringBuilder pieData = new StringBuilder();
		StringBuilder pieColors = new StringBuilder();
		pieLabels.append('[');
		pieData.append('[');
		pieColors.append('[');
		int pieIndex = 0;
		for (DailyCount dc : countryCounts) {
			if (pieIndex > 0) {
				pieLabels.append(',');
				pieData.append(',');
				pieColors.append(',');
			}
			String dial = dc.getDial() == null || dc.getDial().isEmpty() ? "?" : dc.getDial();
			jsString(pieLabels, dial);
			pieData.append(dc.getCnt());
			jsString(pieColors, DIAL_COLORS[pieIndex % DIAL_COLORS.length]);
			pieIndex++;
		}
		pieLabels.append(']');
		pieData.append(']');
		pieColors.append(']');

		request.setAttribute("pieLabels", pieLabels.toString());
		request.setAttribute("pieData", pieData.toString());
		request.setAttribute("pieColors", pieColors.toString());

		// Calls / votes / searches per day chart.
		Object[] activity = DBService.getInstance().getCallsVotesSearchesHistory(30);

		@SuppressWarnings("unchecked")
		List<String> activityLabels = (List<String>) activity[0];
		@SuppressWarnings("unchecked")
		List<Integer> callsData = (List<Integer>) activity[1];
		@SuppressWarnings("unchecked")
		List<Integer> votesData = (List<Integer>) activity[2];
		@SuppressWarnings("unchecked")
		List<Integer> searchesData = (List<Integer>) activity[3];

		StringBuilder activityLabelsJson = new StringBuilder();
		activityLabelsJson.append('[');
		first = true;
		for (String label : activityLabels) {
			if (first) {
				first = false;
			} else {
				activityLabelsJson.append(',');
			}
			jsString(activityLabelsJson, label);
		}
		activityLabelsJson.append(']');

		StringBuilder activityDatasets = new StringBuilder();
		activityDatasets.append('[');
		appendBarDataset(activityDatasets, I18N.getMessage(request, "page.stats.calls"), callsData, "rgb(255, 99, 132)");
		activityDatasets.append(',');
		appendBarDataset(activityDatasets, I18N.getMessage(request, "page.stats.votes"), votesData, "rgb(54, 162, 235)");
		activityDatasets.append(',');
		appendBarDataset(activityDatasets, I18N.getMessage(request, "page.stats.searches"), searchesData, "rgb(255, 206, 86)");
		activityDatasets.append(']');

		request.setAttribute("activityLabels", activityLabelsJson.toString());
		request.setAttribute("activityDatasets", activityDatasets.toString());
	}

	/**
	 * The datasets of the installation statistics as JSON array: one line per client, then the
	 * answerbots.
	 *
	 * @param perAgentData Daily counts by {@link #KNOWN_AGENTS known agent}, largest client first.
	 *        Only the first {@link #VISIBLE_AGENTS} are visible by default.
	 */
	static String installationDatasets(Map<String, List<Integer>> perAgentData, List<Integer> answerbotData,
			String answerbotLabel) {
		StringBuilder datasets = new StringBuilder("[");

		int index = 0;
		for (Map.Entry<String, List<Integer>> entry : perAgentData.entrySet()) {
			String color = DIAL_COLORS[index % DIAL_COLORS.length];

			datasets.append("{\"label\":");
			jsString(datasets, KNOWN_AGENTS.get(entry.getKey()));
			datasets.append(",\"data\":");
			appendIntList(datasets, entry.getValue());
			datasets.append(",\"fill\":false");
			if (index >= VISIBLE_AGENTS) {
				datasets.append(",\"hidden\":true");
			}
			datasets.append(",\"borderColor\":\"").append(color).append("\",\"tension\":0.1},");

			index++;
		}

		// Answerbots (dashed dark cyan line).
		datasets.append("{\"label\":");
		jsString(datasets, answerbotLabel);
		datasets.append(",\"data\":");
		appendIntList(datasets, answerbotData);
		datasets.append(",\"fill\":false,\"borderColor\":\"rgb(0, 139, 139)\",\"borderDash\":[5,5],\"tension\":0.1}");

		return datasets.append(']').toString();
	}

	/**
	 * The given <code>rgb(...)</code> color as half-transparent <code>rgba(...)</code> fill color.
	 */
	private static String transparent(String rgb) {
		return "rgba" + rgb.substring(3, rgb.length() - 1) + ", 0.5)";
	}

	private static void appendBarDataset(StringBuilder sb, String label, List<Integer> values, String color) {
		sb.append("{\"label\":");
		jsString(sb, label);
		sb.append(",\"data\":");
		appendIntList(sb, values);
		sb.append(",\"backgroundColor\":\"").append(color).append("\"}");
	}

	private static void appendIntList(StringBuilder sb, List<Integer> values) {
		sb.append('[');
		boolean first = true;
		for (Integer v : values) {
			if (first) {
				first = false;
			} else {
				sb.append(',');
			}
			sb.append(v.intValue());
		}
		sb.append(']');
	}

	/**
	 * Appends a JSON string literal. The template embeds the chart data unescaped, so the characters
	 * with a meaning in HTML are written as Unicode escapes.
	 */
	static void jsString(StringBuilder js, String txt) {
		js.append('"');
		js.append(txt.replace("\\", "\\\\").replace("\"", "\\\"")
			.replace("<", "\\u003c").replace(">", "\\u003e").replace("&", "\\u0026"));
		js.append('"');
	}

}
