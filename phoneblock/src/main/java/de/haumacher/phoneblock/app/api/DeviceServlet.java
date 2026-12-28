/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.api;

import java.io.IOException;

import org.apache.ibatis.session.SqlSession;

import de.haumacher.msgbuf.json.JsonReader;
import de.haumacher.msgbuf.server.io.ReaderAdapter;
import de.haumacher.phoneblock.app.LoginFilter;
import de.haumacher.phoneblock.app.api.model.DeviceInfo;
import de.haumacher.phoneblock.db.DB;
import de.haumacher.phoneblock.db.DBService;
import de.haumacher.phoneblock.db.DongleNames;
import de.haumacher.phoneblock.db.Users;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.util.ServletUtil;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * Lets a device change the name its user gave it.
 *
 * <p>
 * The device is identified by its API token, whose label is the name. It learns the name with its
 * regular check of the token, see {@link TestConnectServlet}.
 * </p>
 */
@WebServlet(urlPatterns = DeviceServlet.PATH)
public class DeviceServlet extends HttpServlet {

	/** Path of the device API. */
	public static final String PATH = "/api/device";

	@Override
	protected void doPut(HttpServletRequest req, HttpServletResponse resp) throws IOException {
		AuthToken token = LoginFilter.getAuthorization(req);
		if (token == null) {
			ServletUtil.sendAuthenticationRequest(resp);
			return;
		}

		if (req.getCharacterEncoding() == null) {
			// JSON is UTF-8, the default for request bodies is not.
			req.setCharacterEncoding("utf-8");
		}
		DeviceInfo info;
		try {
			info = DeviceInfo.readDeviceInfo(new JsonReader(new ReaderAdapter(req.getReader())));
		} catch (IOException | RuntimeException ex) {
			ServletUtil.sendError(resp, "Invalid JSON.");
			return;
		}

		String label = DongleNames.toLabel(info.getName());
		DB db = DBService.getInstance();
		try (SqlSession session = db.openSession()) {
			session.getMapper(Users.class).renameAuthToken(token.getUserId(), token.getId(), label);
			session.commit();
		}
		sendName(req, resp, label);
	}

	/** Sends the name of the device whose token has the given label. */
	static void sendName(HttpServletRequest req, HttpServletResponse resp, String label) throws IOException {
		ServletUtil.sendResult(req, resp, DeviceInfo.create().setName(DongleNames.toName(label)));
	}

}
