/*
 * Copyright (c) 2022 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.app.api;

import java.io.IOException;

import de.haumacher.phoneblock.app.LoginFilter;
import de.haumacher.phoneblock.db.settings.AuthToken;
import de.haumacher.phoneblock.util.ServletUtil;
import jakarta.servlet.ServletException;
import jakarta.servlet.annotation.WebServlet;
import jakarta.servlet.http.HttpServlet;
import jakarta.servlet.http.HttpServletRequest;
import jakarta.servlet.http.HttpServletResponse;

/**
 * API servlet for testing the connection/authentication.
 */
@WebServlet(urlPatterns = TestConnectServlet.PATH)
public class TestConnectServlet extends HttpServlet {

	public static final String PATH = "/api/test";
	
	@Override
	protected void doGet(HttpServletRequest req, HttpServletResponse resp) throws ServletException, IOException {
		String userName = LoginFilter.getAuthenticatedUser(req);
		if (userName == null) {
			ServletUtil.sendAuthenticationRequest(resp);
			return;
		}
		
		AuthToken token = LoginFilter.getAuthorization(req);
		if (token != null && "json".equals(req.getParameter("format"))) {
			// Only on request: other clients may rely on the text.
			DeviceServlet.sendName(req, resp, token.getLabel());
			return;
		}

		ServletUtil.sendText(resp, "ok");
	}

}
