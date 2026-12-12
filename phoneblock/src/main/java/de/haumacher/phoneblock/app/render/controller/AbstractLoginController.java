package de.haumacher.phoneblock.app.render.controller;

import java.security.SecureRandom;
import java.util.Base64;

import org.thymeleaf.context.WebContext;

import de.haumacher.phoneblock.app.CaptchaAudioServlet;
import de.haumacher.phoneblock.app.EMailVerificationServlet;
import de.haumacher.phoneblock.app.LoginServlet;
import de.haumacher.phoneblock.app.oauth.PhoneBlockConfigFactory;
import de.haumacher.phoneblock.app.render.DefaultController;
import de.haumacher.phoneblock.captcha.Captcha;
import de.haumacher.phoneblock.captcha.CaptchaChallenge;
import de.haumacher.phoneblock.random.SecureRandomService;
import de.haumacher.phoneblock.shared.Language;
import jakarta.servlet.http.HttpServletRequest;

public class AbstractLoginController extends DefaultController {

	@Override
	protected void fillContext(WebContext ctx, HttpServletRequest request) {
		super.fillContext(ctx, request);

		ctx.setVariable("googleClient", PhoneBlockConfigFactory.GOOGLE_CLIENT);
		ctx.setVariable("loginWeb", EMailVerificationServlet.LOGIN_WEB);
		ctx.setVariable("loginMobile", EMailVerificationServlet.LOGIN_MOBILE);
		ctx.setVariable("loginAction", LoginServlet.PATH);
		ctx.setVariable("rememberParam", LoginServlet.REMEMBER_ME_PARAM);
		ctx.setVariable("userNameParam", LoginServlet.USER_NAME_PARAM);
		ctx.setVariable("passwordParam", LoginServlet.PASSWORD_PARAM);
		
		addCaptcha(ctx, request);
	}
	
	/**
	 * Starts a new captcha in the request's session: the image and the spoken code
	 * (#362), both accepted by {@link CaptchaChallenge#consume(jakarta.servlet.http.HttpSession, String)}.
	 */
	public static void addCaptcha(WebContext ctx, HttpServletRequest request) {
		SecureRandom rnd = SecureRandomService.getInstance().getRnd();
		Captcha captcha = new Captcha(rnd);
		Language lang = DefaultController.selectLanguage(request);
		CaptchaChallenge challenge = CaptchaChallenge.create(captcha.getText(), lang.tag, rnd);
		challenge.store(request.getSession());
		
		ctx.setVariable("captchaSrc", "data:image/png;base64, " + Base64.getEncoder().encodeToString(captcha.getPng()));
		ctx.setVariable("captchaAudio", CaptchaAudioServlet.url(challenge));
	}

}
