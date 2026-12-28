package de.haumacher.phoneblock.app;

import java.io.IOException;

import de.haumacher.phoneblock.app.render.TemplateRenderer;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.DongleNames;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.util.LoopbackCallbacks;
import de.haumacher.phoneblock.util.ServletUtil;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Servlet for requesting a fresh authorization token to use for API access from a mobile application.
 *
 * <p>
 * Upon success, control flow is redirected to {@value #MOBILE_RESPONSE} with the token passed as
 * {@value #TOKEN_PARAM} parameter. This URL should be redirected to the native app running on the
 * mobile device.
 * </p>
 *
 * <p>
 * An optional {@value #TOKEN_LABEL} parameter can be provided to give the token a user-visible label that will
 * be displayed in the settings pages.
 * </p>
 */
@WebServlet(urlPatterns = CreateAuthTokenServlet.CREATE_TOKEN)
public class CreateAuthTokenServlet extends HttpServlet {

	public static final String CREATE_TOKEN = "/create-token";

	public static final String MOBILE_LOGIN = "/mobile/login";

	private static final String MOBILE_RESPONSE = "/mobile/response";

	private static final String TOKEN_PARAM = "loginToken";

	/**
	 * Request/session parameter for device label in mobile token creation flow.
	 */
	public static final String TOKEN_LABEL = "tokenLabel";

	/**
	 * Request/session parameter for identifying the app for which a token is issued.
	 */
	public static final String APP_ID = "appId";

	/**
	 * Request/session parameter for a dynamic callback URL — used by the
	 * PhoneBlock dongle, where the callback points back to the dongle's own
	 * LAN-local web UI (e.g. {@code http://answerbot/token-callback}).
	 */
	public static final String CALLBACK = "callback";

	/**
	 * CSRF nonce passed through the login round-trip so the caller can
	 * verify the redirect it receives corresponds to its own request.
	 */
	public static final String STATE = "state";

	/**
	 * App-ID marking a request from a dongle; enables the {@link #CALLBACK}
	 * parameter path.
	 */
	public static final String APP_ID_DONGLE = "PhoneBlockDongle";


	@Override
	protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		resp.sendRedirect(req.getContextPath() + MOBILE_LOGIN);
	}
	
	@Override
	protected void doPost(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		String user = LoginFilter.getAuthenticatedUser(req);
		if (user == null) {
			resp.setStatus(HttpServletResponse.SC_UNAUTHORIZED);
			TemplateRenderer.getInstance(req).process(MOBILE_LOGIN, req, resp);
			return;
		}

		String appId = req.getParameter(APP_ID);
		if (appId == null) {
			appId = "PhoneBlockMobile";
		}

		// Validate the loopback callback parameter BEFORE creating
		// the credential — we don't want to hand out a token if we'd
		// have to refuse to deliver it afterwards.
		String callback = null;
		if (APP_ID_DONGLE.equals(appId)) {
			callback = LoopbackCallbacks.validate(req.getParameter(CALLBACK));
			if (callback == null) {
				ServletUtil.sendMessage(resp, HttpServletResponse.SC_BAD_REQUEST,
					"Ungültige Callback-URL");
				return;
			}
		}

		long now = System.currentTimeMillis();
		DB db = DBService.getInstance();
		String label = req.getParameter(TOKEN_LABEL);
		if (APP_ID_DONGLE.equals(appId)) {
			// The name entered by the user.
			label = DongleNames.toLabel(label);
		}
		AuthToken loginToken = db.createAPIToken(user, now, req.getHeader("User-Agent"), label);

		String redirectUrl = redirectUrl(appId, loginToken.getToken(), req.getParameter(STATE), callback,
			req.getContextPath());
		resp.sendRedirect(redirectUrl);
	}

	/**
	 * The URL to redirect to after the token for the app {@code appId} was created: the redirect URI
	 * registered for a third-party app, the validated dongle callback, or the mobile response page.
	 *
	 * @param appId The app requesting the token.
	 * @param token The created login token.
	 * @param state The {@value #STATE} parameter of the request, round-tripped unchanged.
	 * @param callback The validated dongle callback, only for {@link #APP_ID_DONGLE}.
	 * @param contextPath The servlet context path.
	 */
	static String redirectUrl(String appId, String token, String state, String callback, String contextPath) {
		String redirectUrl;
		// TODO: This might better come from a DB table (registered integrations):
		switch (appId) {
			case "PhoneSpamBlocker":
				redirectUrl = ServletUtil.withParam("PhoneSpamBlocker://auth",
					TOKEN_PARAM, token);
				break;
			case "SpamBlocker":
				redirectUrl = ServletUtil.withParam("spamblocker://auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "kallm":
				redirectUrl = ServletUtil.withParam("kallm://phoneblock-auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "rufnummernsperre":
				redirectUrl = ServletUtil.withParam("rufnummernsperre://phoneblock-auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "AntiScam":
				redirectUrl = ServletUtil.withParam("de.antiscam.app://phoneblock-auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "MySciFiPhoneApp":
				redirectUrl = ServletUtil.withParam("myscifiphone://phoneblock-auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "Telqivo":
				redirectUrl = ServletUtil.withParam("telqivo://auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "phony":
				redirectUrl = ServletUtil.withParam("phony://phoneblock-auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "SmartCallShield":
				redirectUrl = ServletUtil.withParam("smartcallshield://auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "SpamIdent":
				redirectUrl = ServletUtil.withParam("spamident://phoneblock-auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case "CallGate":
				redirectUrl = ServletUtil.withParam("callgate://phoneblock-auth",
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			case APP_ID_DONGLE:
				redirectUrl = ServletUtil.withParam(callback,
					TOKEN_PARAM, token);
				redirectUrl = ServletUtil.withParam(redirectUrl,
					STATE, state);
				break;
			default:
				redirectUrl = ServletUtil.withParam(
					contextPath + MOBILE_RESPONSE,
					TOKEN_PARAM, token);
				break;
		}
		return redirectUrl;
	}

}
