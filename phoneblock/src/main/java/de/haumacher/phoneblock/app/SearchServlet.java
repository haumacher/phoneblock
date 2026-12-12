/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app;

import java.io.IOException;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.Collections;
import java.util.Comparator;
import java.util.Date;
import java.util.Enumeration;
import java.util.GregorianCalendar;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TimeZone;
import java.util.regex.Pattern;
import java.util.stream.Collectors;
import java.util.stream.Stream;

import org.apache.ibatis.session.SqlSession;

import de.haumacher.phoneblock.analysis.NumberAnalyzer;
import de.haumacher.phoneblock.app.api.model.NumberInfo;
import de.haumacher.phoneblock.app.api.model.PhoneInfo;
import de.haumacher.phoneblock.app.api.model.PhoneNumer;
import de.haumacher.phoneblock.app.api.model.Rating;
import de.haumacher.phoneblock.app.api.model.SearchResult;
import de.haumacher.phoneblock.app.api.model.UserComment;
import de.haumacher.phoneblock.app.render.DefaultController;
import de.haumacher.phoneblock.app.render.TemplateRenderer;
import de.haumacher.phoneblock.app.render.controller.PhoneInfoController;
import de.haumacher.phoneblock.db.AggregationInfo;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBDayActivity;
import de.haumacher.phoneblock.db.DBNumberInfo;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.DBUserSettings;
import de.haumacher.phoneblock.db.settings.UserSettings;
import de.haumacher.phoneblock.db.Ratings;
import de.haumacher.phoneblock.db.SpamReports;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.meta.MetaSearchService;
import de.haumacher.phoneblock.shared.Language;
import de.haumacher.phoneblock.util.I18N;
import de.haumacher.phoneblock.util.ServletUtil;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;
import jakarta.servlet.http.HttpSession;

/**
 * Servlet displaying information about a telephone number in the DB.
 */
@WebServlet(urlPatterns = {SearchServlet.NUMS_PREFIX, SearchServlet.NUMS_PREFIX + "/*"})
public class SearchServlet extends HttpServlet {
	
	public static final String THANKS_ATTR = "thanks";

	public static final String TITLE_ATTR = "title";

	public static final String RELATED_NUMBERS_ATTR = "relatedNumbers";

	public static final String SEARCHES_ATTR = "searches";

	public static final String RATINGS_ATTR = "ratings";

	public static final String RATING_ATTR = "rating";

	public static final String SUMMARY_ATTR = "summary";

	public static final String NEXT_ATTR = "next";

	public static final String PREV_ATTR = "prev";

	public static final String NUMBER_ATTR = "number";

	public static final String INFO_ATTR = "info";

	public static final String PATH_ATTR = "path";

	public static final String COMMENTS_ATTR = "comments";

	private static final int ONE_SECOND = 1000;

	private static final int ONE_MINUTE = ONE_SECOND * 60;

	private static final int ONE_HOUR = ONE_MINUTE * 60;

	private static final long ONE_DAY = ONE_HOUR * 24;
	
	public static final long ONE_MONTH = ONE_DAY * 30;

	public static final String NUMS_PREFIX = "/nums";
	
	private static final Pattern GOOD_BOT_PATTERN = Pattern.compile(
			// Search engines
			or("Googlebot"
			, "AdsBot-Google"
			, "Googlebot-Image"
			, "Google-Read-Aloud"

			, "bingbot"
			, "BingPreview"

			, "YandexBot"
			, "YandexImages"
			, "YandexRenderResourcesBot"
			
			, "Qwantbot" // French search engine.
			
			, "Amazonbot"
			, "Applebot"
			, "archive.org_bot"

			, "OAI-SearchBot" // OpenAI's web crawler
			, "ChatGPT-User" // OpenAI's web agent
			, "Bytespider" // Crawler operated by ByteDance
			
			// Social media
			, "DuckDuckGo-Favicons-Bot"
			, "facebookexternalhit"
			, "LinkedInBot"
			, "meta-externalagent"
			, "TikTokSpider"
			, "TelegramBot"
			, "WhatsApp"

			// Monitoring
			, "upz-bot"
			, "statuscake-monitoring"
			, "Monit"

			// Automated tools
			, "Basilisk"
			, "Curl"
			, "python"
			, "libwww-perl"));

	private static final Pattern BAD_BOT_PATTERN = Pattern.compile(
			or("custo"
			, "Barkrowler"
			, "CFNetwork"
			, "Nutch"
			, "Owler"
			
			// Anything that sounds like a bot.
			, "bot"
			, "seo"
			, "spider"
			, "crawler"

			// , "SEOkicks"
			// , "AhrefsBot"
			// , "DataForSeoBot"
			// , "DotBot"
			// , "ImagesiftBot"
			// , "MJ12bot"
			// , "PetalBot"
			// , "SemrushBot"
			// , "SeznamBot"
			), Pattern.CASE_INSENSITIVE);

	public static final Comparator<? super UserComment> COMMENT_ORDER = new Comparator<>() {
		@Override
		public int compare(UserComment c1, UserComment c2) {
			int v = votes(c2) - votes(c1);
			if (v != 0) {
				return v;
			}
			
			int r = rating(c2) - rating(c1);
			if (r != 0) {
				return r;
			}
			
			int l = length(c2) - length(c1);
			if (l != 0) {
				return l;
			}
			
			return Long.compare(c2.getCreated(), c1.getCreated());
		}

		private int length(UserComment c1) {
			int length = c1.getComment() == null ? 0 : c1.getComment().length();
			if (length < 20) {
				return 0;
			}
			if (length < 40) {
				return 1;
			}
			if (length < 80) {
				return 2;
			}
			return 3;
		}

		private int rating(UserComment c1) {
			return c1.getRating() == Rating.A_LEGITIMATE ? 1 : 0;
		}

		private int votes(UserComment c1) {
			return c1.getUp() - c1.getDown();
		}
	};

	/**
	 * The user has pressed the search button on the web page, guess the dial prefix or national numbers.
	 */
	@Override
	protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		String query = req.getParameter("num");
		if (query == null || query.isBlank()) {
			req.setAttribute(NUMBER_ATTR, query);
			TemplateRenderer.getInstance(req).process("/no-such-number", req, resp);
			return;
		}

		String dialPrefix = ServletUtil.lookupDialPrefix(req);
		PhoneNumer number = NumberAnalyzer.extractNumber(query, dialPrefix);
		if (number == null) {
			sendNoSuchNumber(req, resp, query, dialPrefix);
			return;
		}

		// Send to display page.
		resp.sendRedirect(req.getContextPath() +  SearchServlet.NUMS_PREFIX + "/" + number.getZeroZero());
	}

	private static void sendNoSuchNumber(HttpServletRequest req, HttpServletResponse resp, String query, String dialPrefix) throws IOException {
		req.setAttribute(NUMBER_ATTR, query);
		req.setAttribute("rejection", NumberAnalyzer.diagnose(query, dialPrefix));
		TemplateRenderer.getInstance(req).process("/no-such-number", req, resp);
	}

	@Override
	protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		String pathInfo = req.getPathInfo();
		if (pathInfo == null || pathInfo.length() < 1) {
			req.setAttribute(NUMBER_ATTR, "");
			TemplateRenderer.getInstance(req).process("/no-such-number", req, resp);
			return;
		}

		String query = pathInfo.substring(1);

		boolean bot = isBot(req);
		boolean isSeachHit = !bot && req.getParameter("link") == null;

		String dialPrefix = ServletUtil.lookupDialPrefix(req);
		PhoneNumer number = NumberAnalyzer.extractNumber(query, dialPrefix);
		if (number == null) {
			sendNoSuchNumber(req, resp, query, dialPrefix);
			return;
		}
		
		String canonicalPhone = number.getZeroZero();
		if (!canonicalPhone.equals(query)) {
			// Normalize the URL in the browser.
			resp.sendRedirect(req.getContextPath() +  SearchServlet.NUMS_PREFIX + "/" + canonicalPhone);
			return;
		}

		DB db = DBService.getInstance();
		
		SearchResult searchResult;
		int minVotes;
		try (SqlSession session = db.openSession()) {
			UserSettings settings = LoginFilter.getUserSettings(req);
			if (settings == null) {
				minVotes = DB.MIN_VOTES;
			} else {
				minVotes = settings.getMinVotes();
			}
			
			Language pageLang = DefaultController.selectLanguage(req);
			Set<String> langs = new HashSet<>();
			langs.add(pageLang.tag);
			for (Enumeration<Locale> locales = req.getLocales(); locales.hasMoreElements(); ) {
				Locale locale = locales.nextElement();
				Language language = DefaultController.selectLanguage(locale);
				langs.add(language.tag);
			}
			
			searchResult = analyzeDb(db, session, number, dialPrefix, isSeachHit, langs, pageLang);
		}
		
		sendResult(req, resp, searchResult, minVotes);
	}

	public static SearchResult analyze(String query, UserSettings settings, String dialPrefix) {
		DB db = DBService.getInstance();
		try (SqlSession session = db.openSession()) {
			Set<String> langs;
			Language lang;
			if (settings == null) {
				lang = Language.getDefault();
				langs = Collections.singleton(lang.tag);
			} else {
				lang = Language.fromTag(settings.getLang());
				langs = Collections.singleton(settings.getLang());
				dialPrefix = settings.getDialPrefix();
			}

			PhoneNumer number = NumberAnalyzer.extractNumber(query, dialPrefix);
			if (number == null) {
				return null;
			}

			return analyzeDb(db, session, number, dialPrefix, true, langs, lang);
		}
	}

	/**
	 * Collects the information about a number.
	 *
	 * @param langs The language tags of the comments to show.
	 * @param summaryLang The language of the page or API client: the summary is shown only if it
	 *        exists in this language, without a fallback to another one (#160).
	 */
	static SearchResult analyzeDb(DB db, SqlSession session, PhoneNumer number, String dialPrefix, boolean isSeachHit, Set<String> langs, Language summaryLang) {
		SpamReports reports = session.getMapper(SpamReports.class);
		
		String phoneId = NumberAnalyzer.getPhoneId(number);
		
		NumberInfo numberInfo;
		PhoneInfo info;
		List<Integer> searches;
		String aiSummary;
		List<String> relatedNumbers;
		
		String prev;
		String next;
		
		List<? extends UserComment> comments;
		
		// Note: Search for comments first, since new comments may change the state of the number.
		if (isSeachHit) {
			comments = MetaSearchService.getInstance().fetchComments(number, dialPrefix).stream().filter(c -> langs.contains(c.getLang())).toList();
		} else {
			comments = reports.getComments(phoneId, langs);
		}
		
		boolean commit = false;
		
		// An explicit search from the web front-end is recorded as search, since
		// multiple users searching for the same unknown number are an indication for a
		// potential SPAM call.
		if (isSeachHit) {
			long now = System.currentTimeMillis();
			db.addSearchHit(reports, number, dialPrefix, now);
			commit = true;
		}
		
		numberInfo = db.getPhoneInfo(reports, phoneId);
		
		if (reports.isWhiteListed(phoneId)) {
			info = NumberAnalyzer.phoneInfoFromNumber(number)
				.setWhiteListed(true)
				.setRating(Rating.A_LEGITIMATE);
			
			numberInfo.setCalls(0);
			numberInfo.setRawVotes(0);
			numberInfo.setRatingPing(0);
			numberInfo.setRatingPoll(0);
			numberInfo.setRatingAdvertising(0);
			numberInfo.setRatingGamble(0);
			numberInfo.setRatingFraud(0);
			
			relatedNumbers = Collections.emptyList();
		} else {
			AggregationInfo aggregation10 = db.getAggregation10(reports, phoneId);
			AggregationInfo aggregation100 = db.getAggregation100(reports, phoneId);
			
			info = db.getPhoneInfo(numberInfo, aggregation10, aggregation100);
			
			if (aggregation100.getCnt() >= DB.MIN_AGGREGATE_100) {
				relatedNumbers = reports.getRelatedNumbers(aggregation100.getPrefix(), phoneId.length(), db.maxRawSpam(1));
				
				if (comments.isEmpty()) {
					comments = reports.getAllComments(aggregation100.getPrefix(), phoneId.length(), langs);
				}
				
				if (info.getRating() == Rating.B_MISSED) {
					DBNumberInfo aggregateInfo = reports.getPhoneInfoAggregate(aggregation100.getPrefix(), phoneId.length());
					info.setRating(DB.rating(aggregateInfo));
				}
			} else {
				if (aggregation10.getCnt() >= DB.MIN_AGGREGATE_10) {
					relatedNumbers = reports.getRelatedNumbers(aggregation10.getPrefix(), phoneId.length(), db.maxRawSpam(1));

					if (comments.isEmpty()) {
						comments = reports.getAllComments(aggregation10.getPrefix(), phoneId.length(), langs);
					}

					if (info.getRating() == Rating.B_MISSED) {
						DBNumberInfo aggregateInfo = reports.getPhoneInfoAggregate(aggregation10.getPrefix(), phoneId.length());
						info.setRating(DB.rating(aggregateInfo));
					}
				} else {
					relatedNumbers = Collections.emptyList();
				}
			}
		}
		
		searches = db.getNumberActivity(reports, phoneId, 7).stream().map(DBDayActivity::getSearches).collect(Collectors.toList());
		aiSummary = reports.getSummary(phoneId, summaryLang);

		// Navigate only between numbers that still display at least one vote;
		// decayed numbers whose evidence has faded to a rounded 0 are skipped (#300).
		double minRawSpam = db.maxRawSpam(1);
		prev = reports.getPrevPhone(phoneId, minRawSpam);
		next = reports.getNextPhone(phoneId, minRawSpam);

		if (commit) {
			session.commit();
		}

		// Suppress details for numbers rated positively by only a few users to protect personal contacts.
		boolean suppressDetails = !info.isWhiteListed()
				&& info.getVotes() <= 0 && info.getVotesWildcard() <= 0
				&& numberInfo.getRatingLegitimate() < DB.MIN_LEGITIMATE;
		if (suppressDetails) {
			comments = Collections.emptyList();
			aiSummary = null;
			searches = Collections.emptyList();
		}

		// Drop rating-only rows: a personal rating recorded on the black-/whitelist without
		// comment text is stored as a COMMENTS row with an empty COMMENT and must not be shown
		// as a comment.
		comments = comments.stream().filter(c -> c.getComment() != null && !c.getComment().isBlank()).toList();

		// Ensure that equal number of positive and negative comments are shown (white-listed numbers are an exception).
		List<UserComment> positive = comments.stream().filter(c -> c.getRating() == Rating.A_LEGITIMATE).sorted(COMMENT_ORDER).collect(Collectors.toList());
		List<UserComment> negative = comments.stream().filter(c -> c.getRating() != Rating.A_LEGITIMATE).sorted(COMMENT_ORDER).collect(Collectors.toList());

		int positiveCnt = positive.size();
		int negativeCnt = negative.size();
		if (info.isWhiteListed()) {
			positiveCnt = Math.min(10, positiveCnt);
			negativeCnt = 0;
		} else {
			if (positiveCnt > 5) {
				positiveCnt = Math.min(10, Math.max(5, positiveCnt - negativeCnt));
			}
			negativeCnt = Math.min(10 - positiveCnt, negativeCnt);
		}
		List<UserComment> shownComments = new ArrayList<>(positive.subList(0, positiveCnt));
		shownComments.addAll(negative.subList(0, negativeCnt));
		shownComments.sort(COMMENT_ORDER);

		Map<Rating, Integer> ratings;
		if (suppressDetails) {
			ratings = Collections.emptyMap();
		} else {
			ratings = new HashMap<>();
			ratings.put(Rating.A_LEGITIMATE, numberInfo.getRatingLegitimate());
			ratings.put(Rating.C_PING, numberInfo.getRatingPing());
			ratings.put(Rating.D_POLL, numberInfo.getRatingPoll());
			ratings.put(Rating.E_ADVERTISING, numberInfo.getRatingAdvertising());
			ratings.put(Rating.F_GAMBLE, numberInfo.getRatingGamble());
			ratings.put(Rating.G_FRAUD, numberInfo.getRatingFraud());
		}
		
		Rating topRating = info.getRating();
		
		return SearchResult.create()
				.setPhoneId(phoneId)
				.setNumber(number)
				.setComments(shownComments)
				.setInfo(info)
				.setSearches(searches)
				.setAiSummary(aiSummary)
				.setRelatedNumbers(relatedNumbers)
				.setPrev(prev)
				.setNext(next)
				.setTopRating(topRating)
				.setRatings(ratings);
	}

	private void sendResult(HttpServletRequest req, HttpServletResponse resp, SearchResult searchResult, int minVotes) throws ServletException, IOException {
		String ratingAttribute = RatingServlet.ratingAttribute(searchResult.getPhoneId());
		if (getSessionAttribute(req, ratingAttribute) != null) {
			req.setAttribute(THANKS_ATTR, Boolean.TRUE);
		}
		
		PhoneInfo info = searchResult.getInfo();
		String status = status(info.getVotes(), minVotes);
		
		// Limit to 10 comments.
		if (searchResult.getComments().size() > 10) {
			searchResult.setComments(searchResult.getComments().subList(0, 10));
		}
		
		// Shorten comments from meta search.
		for (UserComment comment : searchResult.getComments()) {
			if (comment.getService() != null && !comment.getService().isEmpty()
					&& comment.getComment() != null && comment.getComment().length() > 280) {
				comment.setComment(comment.getComment().substring(0, 277) + "...");
			}

			// Normalize votes.
        	int up = Math.max(0, comment.getUp() - comment.getDown());
          	int down = Math.max(0, comment.getDown() - comment.getUp());
          	comment.setUp(up).setDown(down);
		}
		
		req.setAttribute(COMMENTS_ATTR, searchResult.getComments());

		// The canonical path of this page (use internationalized zeroZero form).
		String canonicalPhone = searchResult.getNumber().getZeroZero();
		req.setAttribute(PATH_ATTR, req.getServletPath() + '/' + canonicalPhone);
		req.setAttribute(DefaultController.CANONICAL_ATTR, "https://phoneblock.net" + req.getContextPath() + req.getServletPath() + '/' + canonicalPhone);
		
		req.setAttribute(INFO_ATTR, info);
		req.setAttribute("searchResult", searchResult);
		req.setAttribute(NUMBER_ATTR, searchResult.getNumber());
		req.setAttribute(PREV_ATTR, searchResult.getPrev());
		req.setAttribute(NEXT_ATTR, searchResult.getNext());
		req.setAttribute(RATING_ATTR, searchResult.getTopRating());
		Map<Rating, Integer> ratings = searchResult.getRatings();
		req.setAttribute(RATINGS_ATTR, ratings);
		List<Integer> searches = searchResult.getSearches();
		req.setAttribute(SEARCHES_ATTR, searches);
		req.setAttribute(RELATED_NUMBERS_ATTR, searchResult.getRelatedNumbers());
		req.setAttribute(TITLE_ATTR, status + ": Rufnummer ☎ " + searchResult.getPhoneId() + " - PhoneBlock");
		
        Language lang = DefaultController.selectLanguage(req);
		req.setAttribute("ratingCssClass", Ratings.getCssClass(searchResult.getTopRating()));
		req.setAttribute("ratingLabelKey", Ratings.getLabelKey(searchResult.getTopRating()));
		
  		String state = info.isWhiteListed()
  			? "whitelisted"
  			: info.getVotes() <= 0
  				? (info.getVotesWildcard() <= 0 ? "legitimate" : "wildcard")
  				: info.getVotes() < minVotes
  					? "suspicious"
  					: "blocked";
		
		req.setAttribute("state", state);

		PhoneNumer number = searchResult.getNumber();
		String displayNumber = number.getShortcut() != null ? number.getShortcut() : number.getZeroZero();
		String descKey;
		Object[] descParams;
		switch (state) {
			case "blocked":
				descKey = "page.phone-info.description.blocked";
				descParams = new Object[] { displayNumber, Integer.valueOf(info.getVotes()) };
				break;
			case "suspicious":
				descKey = "page.phone-info.description.suspicious";
				descParams = new Object[] { displayNumber, Integer.valueOf(info.getVotes()) };
				break;
			case "wildcard":
				descKey = "page.phone-info.description.wildcard";
				descParams = new Object[] { displayNumber, Integer.valueOf(info.getVotesWildcard()) };
				break;
			case "whitelisted":
				descKey = "page.phone-info.description.whitelisted";
				descParams = new Object[] { displayNumber };
				break;
			default:
				descKey = "page.phone-info.description.legitimate";
				descParams = new Object[] { displayNumber };
				break;
		}
		req.setAttribute("titleText", I18N.getMessage(lang.locale, "page.phone-info.title__nr", displayNumber));
		req.setAttribute("descriptionText", I18N.getMessage(lang.locale, descKey, descParams));
		
		// Create ratings chart
		StringBuilder ratingLabels = new StringBuilder();
		StringBuilder ratingData = new StringBuilder();
		StringBuilder ratingBackground = new StringBuilder();
		StringBuilder ratingBorder = new StringBuilder();

		boolean firstRating = true;
		ratingLabels.append('[');
		ratingData.append('[');
		ratingBackground.append('[');
		ratingBorder.append('[');
		for (Rating r : Rating.values()) {
			if (r == Rating.B_MISSED) {
				continue;
			}
			if (firstRating) {
				firstRating = false;
			} else {
				ratingLabels.append(',');
				ratingData.append(',');
				ratingBackground.append(',');
				ratingBorder.append(',');
			}
			jsString(ratingLabels, I18N.getMessage(lang.locale, Ratings.getLabelKey(r)));

			ratingData.append(ratings.getOrDefault(r, 0));

			String rgb = Ratings.getRGB(r);
			jsString(ratingBackground, "rgba(" + rgb + ", 0.2)");

			jsString(ratingBorder, "rgba(" + rgb + ", 1)");
		}
		ratingLabels.append(']');
		ratingData.append(']');
		ratingBackground.append(']');
		ratingBorder.append(']');
		
		req.setAttribute("ratingLabels", ratingLabels.toString());
		req.setAttribute("ratingData", ratingData.toString());
		req.setAttribute("ratingBackground", ratingBackground.toString());
		req.setAttribute("ratingBorder", ratingBorder.toString());
		
		// Per-number activity chart: searches, blocked calls and votes per day.
		// Skipped when details are suppressed (then SEARCHES_ATTR is empty and the
		// template hides the chart anyway).
		if (!searches.isEmpty()) {
			List<DBDayActivity> activity = DBService.getInstance().getNumberActivity(searchResult.getPhoneId(), 7);

			SimpleDateFormat fmt = new SimpleDateFormat("dd.MM.");
			fmt.setTimeZone(TimeZone.getTimeZone("UTC"));

			StringBuilder searchLabels = new StringBuilder("[");
			StringBuilder searchData = new StringBuilder("[");
			StringBuilder callsData = new StringBuilder("[");
			StringBuilder votesData = new StringBuilder("[");

			boolean first = true;
			for (DBDayActivity a : activity) {
				if (first) {
					first = false;
				} else {
					searchLabels.append(',');
					searchData.append(',');
					callsData.append(',');
					votesData.append(',');
				}
				jsString(searchLabels, fmt.format(new Date(a.getEpochDay() * DB.MILLIS_PER_DAY)));
				searchData.append(a.getSearches());
				callsData.append(a.getCalls());
				votesData.append(a.getVotes());
			}
			searchLabels.append(']');
			searchData.append(']');
			callsData.append(']');
			votesData.append(']');

			req.setAttribute("searchLabels", searchLabels.toString());
			req.setAttribute("searchData", searchData.toString());
			req.setAttribute("callsData", callsData.toString());
			req.setAttribute("votesData", votesData.toString());
		}

		TemplateRenderer.getInstance(req).process(PhoneInfoController.PHONE_INFO_PAGE, req, resp);
	}

	private static void jsString(StringBuilder js, String txt) {
		js.append('"');
		js.append(txt.replace("\"", "\\\""));
		js.append('"');
	}

	/** 
	 * Whether the request is from a known bot.
	 */
	public static boolean isBot(HttpServletRequest req) {
		String userAgent = req.getHeader("User-Agent");
		return userAgent == null || GOOD_BOT_PATTERN.matcher(userAgent).find() || BAD_BOT_PATTERN.matcher(userAgent).find();
	}

	/** 
	 * Whether the request is from "good" bot that is allowed to access the contents without proof of work.
	 */
	public static boolean isGoodBot(HttpServletRequest req) {
		String userAgent = req.getHeader("User-Agent");
		return userAgent != null && GOOD_BOT_PATTERN.matcher(userAgent).find();
	}
	
	private static String or(String... strs) {
		return Stream.of(strs).map(Pattern::quote).collect(Collectors.joining("|"));
	}

	private static Object getSessionAttribute(HttpServletRequest req, String attribute) {
		HttpSession session = req.getSession(false);
		if (session == null) {
			return null;
		}
		return session.getAttribute(attribute);
	}

	private String status(int votes, int minVotes) {
		if (votes <= 0) {
			return "Keine Beschwerden";
		} else if (votes < minVotes) {
			return "Spamverdacht";
		} else {
			return "Blockiert";
		}
	}

}
