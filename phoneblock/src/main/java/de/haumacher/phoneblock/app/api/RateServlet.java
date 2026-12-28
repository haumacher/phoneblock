/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.api;

import java.io.IOException;

import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

import de.haumacher.msgbuf.json.JsonReader;
import de.haumacher.msgbuf.server.io.ReaderAdapter;
import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.analysis.NumberRejection;
import de.haumacher.phoneblock.app.LoginFilter;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.RateRequest;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.util.ServletUtil;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Servlet that adds a rating to a phone number.
 */
@WebServlet(urlPatterns = RateServlet.PATH)
public class RateServlet extends HttpServlet {

	private static final Logger LOG = LoggerFactory.getLogger(RateServlet.class);

	public static final String PATH = "/api/rate";

	@Override
	protected void service(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		try {
			super.service(req, resp);
		} catch (Exception ex) {
			LOG.error("Request failed.", ex);

			String message = ex.getMessage();
			ServletUtil.sendMessage(resp, HttpServletResponse.SC_INTERNAL_SERVER_ERROR,
				ex.getClass().getName() + (message == null ? "" : ": " + message));
		}
	}

	@Override
	protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		String userName = LoginFilter.getAuthenticatedUser(req);
		if (userName == null) {
			ServletUtil.sendAuthenticationRequest(resp);
			return;
		}

		RateRequest rateRequest = RateRequest.readRateRequest(new JsonReader(new ReaderAdapter(req.getReader())));

		String phoneText = rateRequest.getPhone();
		
		String dialPrefix = ServletUtil.lookupDialPrefix(req);
		PhoneNumer number = NumberAnalyzer.parsePhoneNumber(phoneText, dialPrefix);
		if (number == null) {
			if (!phoneText.contains("*")) {
				// Wildcards are already logged by the analyzer.
				LOG.warn("Rating rejected: {}", describeRejection(phoneText, dialPrefix, req.getHeader("User-Agent")));
			}
			ServletUtil.sendError(resp, "Invalid phone number.");
			return;
		}

		Rating rating = rateRequest.getRating();
		DBService.getInstance().addRating(userName, number, null, rating, rateRequest.getComment(), null, System.currentTimeMillis());
		
		ServletUtil.sendMessage(resp, HttpServletResponse.SC_OK, "Rating recorded.");
	}

	/**
	 * Describes why the given text is no phone number, without the number itself: it must not
	 * appear in the log.
	 */
	static String describeRejection(String phoneText, String dialPrefix, String userAgent) {
		NumberRejection rejection = NumberAnalyzer.diagnose(phoneText, dialPrefix);

		StringBuilder result = new StringBuilder();
		result.append(rejection == null ? "UNKNOWN" : rejection.getReason().name());
		result.append(", ").append(phoneText.chars().filter(Character::isDigit).count()).append(" digits");
		if (rejection != null && rejection.getCountryCode() != null) {
			result.append(", country ").append(rejection.getCountryCode());
		}
		if (rejection != null && rejection.getPrefix() != null) {
			result.append(", area code ").append(rejection.getPrefix()).append(" needs ")
				.append(rejection.getMinDigits()).append(" digits after the country code, has ")
				.append(rejection.getDigits());
		}
		result.append(", client ").append(clientName(userAgent));
		return result.toString();
	}

	/** The product name of the given user agent, without version and device ID. */
	private static String clientName(String userAgent) {
		if (userAgent == null) {
			return "unknown";
		}
		String name = userAgent.split("[/(]", 2)[0].replaceAll("[^A-Za-z0-9 ._-]", "").strip();
		return name.isEmpty() ? "unknown" : name.substring(0, Math.min(name.length(), 40));
	}

}
